// P0020 (B0021, B0113). The keyboard comes from raw input (enhanced/input/raw_input.h). DirectInput still lists it and
// names its keys, but never holds it.
// P0158: also which keys were down at each moment of the time that the frame stands for (enhanced/input/moments.h).
#include "code/platforms/windows/engineservices/input/hid/directinputkeyboard.h"
#include "code/engineservices/timer/timer.h"
#include "input/moments.h"
#include "input/raw_input.h"

FC4_CRT HWND GetForegroundWindow();
extern "C" __declspec(dllimport) void* GetModuleHandleW(const wchar_t* name);
FC4_EXTERN_STATIC(const unsigned char, m_USBKeyToDInputKey, [256]);  // DIK codes by USB HID usage

namespace HID {
static RawInput::Switch s_keys[256];
static HWND s_window;  // that it was acquired for

// The original shows these keys as their twins too, since its key bindings only know the twins.
static struct Twin {
    unsigned char usage, key, twin;
    bool hasBinding = false;  // of its own: then it isn't the twin's any more
    bool isDown = false, wasDown = false;  // in this frame and the last
} s_twins[] = {
    {0x58, DIK_NUMPADENTER, DIK_RETURN}, {0x64, DIK_OEM_102, DIK_BACKSLASH}, {0xE4, DIK_RCONTROL, DIK_LCONTROL},
    {0xE5, DIK_RSHIFT, DIK_LSHIFT},      {0xE6, DIK_RMENU, DIK_LMENU},
};

static void ShowTwins(unsigned char* keys) {
    for (const Twin& twin : s_twins)
        if (!twin.hasBinding)
            keys[twin.twin] |= keys[twin.key];
}

// --- P0158
static struct {
    bool isDown[256];      // at the end of the last frame, by the events
    long long nextEvent;
    unsigned int frame;    // of the timer
    unsigned int count;
    KeyMoment moments[MAX_KEY_MOMENTS];
} s_past;
static unsigned char s_keysThen[256];
static bool s_isShowingThen;

static void ForgetPast() {
    s_past.nextEvent = RawInput::GetEventCount();
    s_past.count = 0;
    for (uint32 key = 0; key < 256; ++key)
        s_past.isDown[key] = RawInput::GetChanges(key) & 1;
}

static void NoteMoments() {
    unsigned int frame = CTimer::GetInstance()->GetFrameCounter();
    if (s_past.frame == frame)
        return;  // another keyboard: they all show the same keys
    s_past.frame = frame;
    s_past.count = 0;
    const long long end = RawInput::GetEventCount();
    if (end - s_past.nextEvent >= RawInput::EVENT_CAPACITY)
        return ForgetPast();
    RawInput::Event event;
    for (; s_past.nextEvent < end; ++s_past.nextEvent) {
        if (!RawInput::GetEvent(s_past.nextEvent, event))
            return ForgetPast();
        if (event.code >= 256)
            continue;
        if (s_past.count == MAX_KEY_MOMENTS) {  // nobody types that fast; the oldest one is as if it had been before
            const KeyMoment& oldest = s_past.moments[0];
            s_past.isDown[oldest.key] = oldest.isDown;
            memmove(s_past.moments, s_past.moments + 1, sizeof(KeyMoment) * --s_past.count);
        }
        s_past.moments[s_past.count++] = {GetShareOfFrame(event.time), (unsigned char)event.code, event.isDown};
    }
}

// Once the frame's moments have been used, what they lead to is where the next frame starts.
static void PassMoments() {
    for (unsigned int i = 0; i < s_past.count; ++i)
        s_past.isDown[s_past.moments[i].key] = s_past.moments[i].isDown;
    s_past.count = 0;
}
}  // namespace HID

const KeyMoment* GetKeyMoments(unsigned int& count) {
    count = HID::s_past.frame == CTimer::GetInstance()->GetFrameCounter() ? HID::s_past.count : 0;
    return HID::s_past.moments;
}

void ShowKeysAfter(unsigned int moments) {
    HID::s_isShowingThen = true;
    for (unsigned int key = 0; key < 256; ++key)
        HID::s_keysThen[key] = HID::s_past.isDown[key] ? 0x80 : 0;
    for (unsigned int i = 0; i < moments; ++i)
        HID::s_keysThen[HID::s_past.moments[i].key] = HID::s_past.moments[i].isDown ? 0x80 : 0;
    HID::ShowTwins(HID::s_keysThen);
}

void ShowKeysOfFrame() { HID::s_isShowingThen = false; }

namespace HID {
// 180098D60
bool DirectInputKeyboard::Acquire(HWND window, bool) {
    if (m_isAcquired)
        return true;
    if (!window || !m_device || GetForegroundWindow() != GetMasterWindow(window) || !RawInput::Start(RawInput::KEYBOARD))
        return false;
    RawInput::Resync();
    for (uint32 key = 0; key < 256; ++key)
        s_keys[key].seen = RawInput::GetChanges(key);
    ForgetPast();
    s_window = window;
    m_isAcquired = true;
    return true;
}

// 180095580  Only a control that is bound to a key asks for its value.
float DirectInputKeyboard::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    for (Twin& twin : s_twins)
        if (twin.usage == inputIndex)
            twin.hasBinding = true;
    if (inputIndex >= INVALID_INPUT_INDEX)
        return 0.0f;
    if (s_isShowingThen)
        return s_keysThen[m_USBKeyToDInputKey[inputIndex]] ? 1.0f : 0.0f;
    uint32 state = m_currentFrame ^ (frame != InputDriver::FI_CURRENT_FRAME ? 1 : 0);
    return m_state[state][m_USBKeyToDInputKey[inputIndex]] & 0x80 ? 1.0f : 0.0f;
}

// 180095310
long DirectInputKeyboard::UpdateDeviceState(uint32 frame) {
    unsigned char* keys = m_state[frame];
    memset(keys, 0, sizeof(m_state[frame]));
    for (Twin& twin : s_twins) {
        twin.wasDown = twin.isDown;
        twin.isDown = false;
    }
    if (!m_device)
        return DIERR_NOTINITIALIZED;
    if (GetForegroundWindow() != GetMasterWindow(s_window)) {  // the next Acquire waits until it is back
        m_isAcquired = false;
        return 0;
    }
    if (s_past.frame != CTimer::GetInstance()->GetFrameCounter())
        PassMoments();
    NoteMoments();
    RawInput::ReadKeyboard(s_keys, keys);
    for (Twin& twin : s_twins)
        twin.isDown = keys[twin.key] != 0;
    ShowTwins(keys);
    if (keys[DIK_LSHIFT] | keys[DIK_RSHIFT]) {  // the shortcuts of the Steam and Uplay overlays
        if (GetModuleHandleW(L"GameOverlayRenderer64.dll"))
            keys[DIK_TAB] = 0;
        keys[DIK_F2] = 0;
    }
    return 0;
}

// For the key binding screen (P0118). It asks through here and not through GetInputValue, which is for bound keys.
unsigned char GetPressedTwin() {
    for (Twin& twin : s_twins) {
        twin.hasBinding = false;  // the screen changes the bindings; the controls that are bound ask again
        if (twin.isDown && !twin.wasDown)
            return twin.usage;
    }
    return 0;
}
}  // namespace HID
