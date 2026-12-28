// P0020 (B0021, B0113). The keyboard comes from raw input (enhanced/input/raw_input.h). DirectInput still lists it and
// names its keys, but never holds it.
// P0158: also which keys were down at each moment of the time that the frame stands for (enhanced/input/moments.h).
#include "code/platforms/windows/engineservices/input/hid/directinputkeyboard.h"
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

// 180098D60
bool DirectInputKeyboard::Acquire(HWND window, bool) {
    if (m_isAcquired)
        return true;
    if (!window || !m_device || GetForegroundWindow() != GetMasterWindow(window) || !RawInput::Start(RawInput::KEYBOARD))
        return false;
    RawInput::Resync();
    for (uint32 key = 0; key < 256; ++key)
        s_keys[key].seen = RawInput::GetSeenChanges(key);
    ForgetInputMoments();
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
    if (const bool* isDown = GetShownKeys()) {
        const unsigned char key = m_USBKeyToDInputKey[inputIndex];
        bool isShown = isDown[key];
        for (const Twin& twin : s_twins)
            isShown |= twin.twin == key && !twin.hasBinding && isDown[twin.key];
        return isShown ? 1.0f : 0.0f;
    }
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
    NoteInputMoments();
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
