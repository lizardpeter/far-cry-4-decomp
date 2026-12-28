// P0020 (B0018, B0020, B0113). The mouse comes from raw input (enhanced/input/raw_input.h): every count of every mouse,
// and every click however short. DirectInput still lists the mouse and names its buttons, but never holds it.
// The Windows cursor, which menus use, is treated as in the original.
#include "code/platforms/windows/engineservices/input/hid/directinputmouse.h"
#include "input/moments.h"
#include "input/raw_input.h"
#include "present/reflex.h"
#include "runtime/enhanced.h"

FC4_CRT HWND GetForegroundWindow();
FC4_CRT int GetSystemMetrics(int index);

FC4_ORIGINAL(float, OriginalGetInputValue, "?GetInputValue@DirectInputMouse@HID@@UEAAMEW4FrameIndex@InputDriver@2@@Z",
             HID::DirectInputMouse* self, unsigned char inputIndex, HID::InputDriver::FrameIndex frame);

namespace HID {
enum { WHEEL_NOTCH = 120, SM_SWAPBUTTON = 23 };

// What the game has seen. One for all: DirectInput lists more than one mouse only on some systems, and the game listens
// to the first, which here has the counts of all.
static RawInput::Motion s_motion;
static long long s_wheel;
static bool s_wasWheelTurned;
static RawInput::Switch s_buttons[RawInput::CODE_COUNT - RawInput::BUTTON_LEFT];

// Our name: inlined everywhere in the original.
__forceinline void DirectInputMouse::ClipCursorToWindow() const {
    HWND window = m_clipWindow ? m_clipWindow : m_window;
    RECT rect;
    GetClientRect(window, &rect);
    ClientToScreen(window, reinterpret_cast<POINT*>(&rect.left));
    ClientToScreen(window, reinterpret_cast<POINT*>(&rect.right));
    ClipCursor(&rect);
}

// 180098E40  What happened while the game didn't have the mouse is forgotten; a button that is held is down.
bool DirectInputMouse::Acquire(HWND window, bool acquireMouse) {
    if (!acquireMouse)
        return false;
    if (m_isAcquired)
        return true;
    m_window = window;
    RECT rect;
    if (!window || !m_device || !GetClientRect(window, &rect))
        return false;
    m_width = rect.right - rect.left;
    m_height = rect.bottom - rect.top;
    GetCursorPos(&m_cursor);
    if (GetForegroundWindow() != GetMasterWindow(window) || !RawInput::Start(RawInput::MOUSE))
        return false;
    RawInput::Resync();
    s_motion = RawInput::GetSeenMotion();
    s_wheel = RawInput::GetSeenWheel();
    s_wasWheelTurned = false;
    for (uint32 b = 0; b < sizeof(s_buttons) / sizeof(s_buttons[0]); ++b)
        s_buttons[b].seen = RawInput::GetSeenChanges(RawInput::BUTTON_LEFT + b);
    RawInput::SetGameMotion({s_motion, true});
    ForgetInputMoments();
    EnhancedReflexMarker(kReflexInputSample);
    m_isAcquired = true;
    if (m_isExclusive)
        ClipCursorToWindow();
    else
        ClipCursor(nullptr);
    POINT cursor;
    GetCursorPos(&cursor);
    SetCursorPos(cursor.x, cursor.y);
    return true;
}

// 1800957D0
void DirectInputMouse::Unacquire(HWND window, bool keepMouse) {
    if (m_isAcquired && (!window || !keepMouse)) {
        RawInput::SetGameMotion({s_motion, false});
        m_isAcquired = false;
    }
}

// The counts since `last`, which moves on by what is returned: what doesn't fit a long stays for the next frame.
static long Take(long long& last, long long now) {
    long long counts = now - last;
    long taken = counts > 0x7fffffff ? 0x7fffffff : counts < -0x7fffffff ? -0x7fffffff : static_cast<long>(counts);
    last += taken;
    return taken;
}

// 180095810  A window whose size can't be read no longer keeps the mouse from being read.
long DirectInputMouse::UpdateDeviceState(uint32 frame) {
    DIMOUSESTATE2& state = m_state[frame];
    memset(&state, 0, sizeof(state));
    if (!m_device)
        return DIERR_NOTINITIALIZED;
    if (GetForegroundWindow() != GetMasterWindow(m_window)) {  // the next Acquire waits until it is back
        Unacquire(nullptr, false);
        return 0;
    }
    if (m_isExclusive) {
        ClipCursorToWindow();
    } else {
        GetCursorPos(&m_cursor);
        RECT rect;
        POINT cursor = m_cursor;
        if (GetClientRect(m_window, &rect) && ScreenToClient(m_window, &cursor)) {
            m_width = rect.right - rect.left;
            m_height = rect.bottom - rect.top;
            if (cursor.x >= 0 && cursor.x < m_width)
                m_positionX = static_cast<float>(cursor.x) / static_cast<float>(m_width);
            if (cursor.y >= 0 && cursor.y < m_height)
                m_positionY = static_cast<float>(cursor.y) / static_cast<float>(m_height);
        }
    }

    NoteInputMoments();
    RawInput::Motion motion = RawInput::GetSeenMotion();
    state.lX = Take(s_motion.x, motion.x);
    state.lY = Take(s_motion.y, motion.y);
    s_motion.time = motion.time;
    RawInput::SetGameMotion({s_motion, true});
    EnhancedReflexMarker(kReflexInputSample);

    // Whole notches: fine wheels report parts of one, which no binding would react to. Between two turns the wheel rests
    // for a frame, so that a binding for a press gets each.
    long long turn = RawInput::GetSeenWheel() - s_wheel;
    if (s_wasWheelTurned)
        turn = 0;
    state.lZ = static_cast<long>(turn / WHEEL_NOTCH * WHEEL_NOTCH);
    s_wheel += state.lZ;
    s_wasWheelTurned = state.lZ != 0;

    // Bindings mean the primary button, wherever Windows' settings put it.
    uint32 swapped = GetSystemMetrics(SM_SWAPBUTTON) ? 1 : 0;
    for (uint32 b = 0; b < sizeof(s_buttons) / sizeof(s_buttons[0]); ++b)
        if (s_buttons[b].Next(RawInput::GetSeenChanges(RawInput::BUTTON_LEFT + b)))
            state.rgbButtons[b < 2 ? b ^ swapped : b] = 0x80;
    return 0;
}

// P0158. 180095A30
float DirectInputMouse::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    const bool* isDown = inputIndex < RawInput::CODE_COUNT - RawInput::BUTTON_LEFT ? GetShownKeys() : nullptr;
    if (!isDown)
        return OriginalGetInputValue(this, inputIndex, frame);
    if (inputIndex < 2 && GetSystemMetrics(SM_SWAPBUTTON))
        inputIndex ^= 1;
    return isDown[RawInput::BUTTON_LEFT + inputIndex] ? 1.0f : 0.0f;
}
}  // namespace HID
