// HID::DirectInputKeyboard. The original's symbols carry no path for this file: this one is ours.
#include "code/platforms/windows/engineservices/input/hid/directinputkeyboard.h"

// 1825DAF50  The DIK code of each USB HID usage (HID::KeyboardInput), 0 for none.
FC4_STATIC(const unsigned char, m_USBKeyToDInputKey, [256]) = {
    0x00, 0x00, 0x00, 0x00, 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26,
    0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C, 0x02, 0x03,
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x1C, 0x01, 0x0E, 0x0F, 0x39, 0x0C, 0x0D, 0x1A,
    0x1B, 0x2B, 0x29, 0x27, 0x28, 0x29, 0x33, 0x34, 0x35, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40,
    0x41, 0x42, 0x43, 0x44, 0x57, 0x58, 0xB7, 0x46, 0xC5, 0xD2, 0xC7, 0xC9, 0xD3, 0xCF, 0xD1, 0xCD,
    0xCB, 0xD0, 0xC8, 0x45, 0xB5, 0x37, 0x4A, 0x4E, 0x9C, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47,
    0x48, 0x49, 0x52, 0x53, 0x56, 0xDD, 0xDE, 0x8D, 0x64, 0x65, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA0,
    0xB0, 0xAE, 0x00, 0x00, 0x00, 0xB3, 0x8D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x94, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x1D, 0x2A, 0x38, 0xDB, 0x9D, 0x36, 0xB8, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// 182CCD220  A static of _GetInputName in the original, hence its symbol.
DIDEVICEOBJECTINSTANCEW KeyInfo __asm__(
    "?InputInfo@?9??_GetInputName@DirectInputKeyboard@HID@@UEAAPEBGE@Z@4UDIDEVICEOBJECTINSTANCEW@@A");

namespace HID {
// 18009B420
bool DirectInputKeyboard::Setup(IDirectInput8W* directInput) {
    if (!DirectInputDevice::Setup(directInput) || !m_device)
        return false;
    if (m_device->SetDataFormat(&c_dfDIKeyboard) < 0) {
        ReleaseDevice();
        return false;
    }
    PreCacheInputNames(INVALID_INPUT_INDEX);
    m_isValid = true;
    return true;
}

// 1800952E0
void DirectInputKeyboard::ResetState(bool resetIdleTime) {
    m_currentFrame = 0;
    if (resetIdleTime)
        m_idleTime = 0.0f;
    memset(m_state, 0, sizeof(m_state));
}

// 180098D60
bool DirectInputKeyboard::Acquire(HWND window, bool acquireMouse) {
    if (m_isAcquired)
        return true;
    if (!window || !m_device)
        return false;
    HWND master = GetMasterWindow(window);
    if (m_device->SetCooperativeLevel(master, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND | DISCL_NOWINKEY) < 0) {
        ReleaseDevice();
        return false;
    }
    return DirectInputDevice::Acquire(window, acquireMouse);
}

// 180095310  Left and right modifiers, both Enter keys and the two keys for \ are merged into one of each pair.
long DirectInputKeyboard::UpdateDeviceState(uint32 frame) {
    if (!m_device)
        return DIERR_NOTINITIALIZED;
    unsigned char* keys = m_state[frame];
    long result = m_device->GetDeviceState(sizeof(m_state[0]), keys);
    keys[DIK_RETURN] |= keys[DIK_NUMPADENTER];
    keys[DIK_LCONTROL] |= keys[DIK_RCONTROL];
    keys[DIK_LSHIFT] |= keys[DIK_RSHIFT];
    keys[DIK_BACKSLASH] |= keys[DIK_OEM_102];
    keys[DIK_LMENU] |= keys[DIK_RMENU];
    if (keys[DIK_LSHIFT]) {  // the shortcuts of the Steam and Uplay overlays
        keys[DIK_TAB] = 0;
        keys[DIK_F2] = 0;
    }
    return result;
}

// 1800953A0
void DirectInputKeyboard::UpdateDeviceIdleState(uint32 frame) { memset(m_state[frame], 0, sizeof(m_state[frame])); }

// 1800953C0
bool DirectInputKeyboard::HasThereBeenAnyKeyInput() {
    const unsigned char* previous = m_state[m_currentFrame ^ 1];
    const unsigned char* current = m_state[m_currentFrame];
    for (uint64 i = 0; i < sizeof(m_state[0]); ++i) {
        if (current[i] && !previous[i])
            return true;
    }
    return false;
}

// 180095550  The last key code is left out.
bool DirectInputKeyboard::IsIdle() const {
    for (uint64 i = 0; i < 0xff; ++i) {
        if (m_state[m_currentFrame][i] & 0x80)
            return false;
    }
    return true;
}

// 180095580
float DirectInputKeyboard::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    if (inputIndex >= INVALID_INPUT_INDEX)
        return 0.0f;
    uint32 state = m_currentFrame ^ (frame != InputDriver::FI_CURRENT_FRAME ? 1 : 0);
    return m_state[state][m_USBKeyToDInputKey[inputIndex]] & 0x80 ? 1.0f : 0.0f;
}

// 1800955D0  In the keyboard layout's language. The German name of the keypad's / is replaced.
const WCHAR* DirectInputKeyboard::_GetInputName(unsigned char inputIndex) {
    if (inputIndex >= INVALID_INPUT_INDEX || !m_device)
        return FC4_WIDE("");
    KeyInfo.dwSize = sizeof(KeyInfo);
    if (m_device->GetObjectInfo(&KeyInfo, m_USBKeyToDInputKey[inputIndex], DIPH_BYOFFSET) < 0)
        return FC4_WIDE("");
    if (inputIndex == KEYPAD_SLASH) {
        const WCHAR* german = FC4_WIDE(" (ZEHNERTASTATUR)");
        const WCHAR* name = KeyInfo.tszName;
        while (*german && *name == *german)
            ++name, ++german;
        if (*name == *german)
            CopyString(KeyInfo.tszName, 260, FC4_WIDE("/"));
    }
    return KeyInfo.tszName;
}

// 1800956C0
long DirectInputKeyboard::GetInputIndex(SpecificInput specificInput) {
    if (specificInput == SPECIFIC_INPUT_OK)
        return KEY_RETURN;
    if (specificInput == SPECIFIC_INPUT_CANCEL)
        return KEY_ESCAPE;
    return -1;
}

// 1800956E0
long DirectInputKeyboard::GetLowLevelInputIndex(unsigned char inputIndex) {
    return inputIndex < INVALID_INPUT_INDEX ? inputIndex : 0;
}

// 1800956F0
InputType DirectInputKeyboard::GetInputType(unsigned char inputIndex) {
    return inputIndex < INVALID_INPUT_INDEX ? INPUT_TYPE_BUTTON : INPUT_TYPE_INVALID;
}

// 180096060  shared with DirectInputJoystick's
float DirectInputKeyboard::GetInputAnalogThreshold(unsigned char) { return HID_PRESSED_ANALOG_THRESHOLD; }
}  // namespace HID
