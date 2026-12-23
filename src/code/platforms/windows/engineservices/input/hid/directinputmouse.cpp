// HID::DirectInputMouse. The original's symbols carry no path for this file: this one is ours.
#include "code/platforms/windows/engineservices/input/hid/directinputmouse.h"

// Statics of _GetInputName in the original, hence their symbols.
WCHAR MouseInputName[261] __asm__("?InputName@?BJ@??_GetInputName@DirectInputMouse@HID@@UEAAPEBGE@Z@4PAGA");  // 182CCD460
DIDEVICEOBJECTINSTANCEW MouseInputInfo __asm__(  // 182CCD670
    "?InputInfo@?BG@??_GetInputName@DirectInputMouse@HID@@UEAAPEBGE@Z@4UDIDEVICEOBJECTINSTANCEW@@A");

namespace HID {
// Our name: inlined everywhere.
__forceinline void DirectInputMouse::ClipCursorToWindow() const {
    HWND window = m_clipWindow ? m_clipWindow : m_window;
    RECT rect;
    GetClientRect(window, &rect);
    ClientToScreen(window, reinterpret_cast<POINT*>(&rect.left));
    ClientToScreen(window, reinterpret_cast<POINT*>(&rect.right));
    ClipCursor(&rect);
}

// 18009B4A0
bool DirectInputMouse::Setup(IDirectInput8W* directInput) {
    if (!DirectInputDevice::Setup(directInput) || !m_device)
        return false;
    if (m_device->SetDataFormat(&c_dfDIMouse2) < 0) {
        ReleaseDevice();
        return false;
    }
    PreCacheInputNames(MOUSE_INPUT_COUNT);
    m_isValid = true;
    return true;
}

// 180095790
void DirectInputMouse::ResetState(bool resetIdleTime) {
    m_currentFrame = 0;
    if (resetIdleTime)
        m_idleTime = 0.0f;
    memset(m_state, 0, sizeof(m_state));
}

// 180098E40
bool DirectInputMouse::Acquire(HWND window, bool acquireMouse) {
    if (!acquireMouse)
        return false;
    if (m_isAcquired)
        return true;
    Unacquire(nullptr, false);
    m_window = window;
    RECT rect;
    if (!window || !m_device || !GetClientRect(window, &rect))
        return false;
    m_width = rect.right - rect.left;
    m_height = rect.bottom - rect.top;
    GetCursorPos(&m_cursor);
    if (m_device->SetCooperativeLevel(GetMasterWindow(window), DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) < 0) {
        ReleaseDevice();
        return false;
    }
    if (!DirectInputDevice::Acquire(window, true))
        return false;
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
        if (m_device)
            m_device->Unacquire();
        m_isAcquired = false;
    }
}

// 180095700
bool DirectInputMouse::IsMouseCaptured() const { return m_isAcquired; }

// 180095710
void DirectInputMouse::SetMouseExclusive(bool exclusive, HWND window) {
    m_isExclusive = exclusive;
    m_clipWindow = window;
    if (!m_isAcquired)
        return;
    if (exclusive)
        ClipCursorToWindow();
    else
        ClipCursor(nullptr);
}

// 180095810  When the window's size can't be read the device isn't either, yet the result is success: the caller then
// takes the state of two frames ago for the new one.
long DirectInputMouse::UpdateDeviceState(uint32 frame) {
    if (!m_isExclusive) {
        GetCursorPos(&m_cursor);
        if (m_window) {
            RECT rect;
            if (!GetClientRect(m_window, &rect))
                return 0;
            m_width = rect.right - rect.left;
            m_height = rect.bottom - rect.top;
            POINT cursor = m_cursor;
            if (ScreenToClient(m_window, &cursor)) {
                if (m_width > 0 && cursor.x >= 0 && cursor.x < m_width)
                    m_positionX = static_cast<float>(cursor.x) / static_cast<float>(m_width);
                if (m_height > 0 && cursor.y >= 0 && cursor.y < m_height)
                    m_positionY = static_cast<float>(cursor.y) / static_cast<float>(m_height);
            }
        }
    } else if (m_isAcquired) {
        ClipCursorToWindow();
    }
    if (!m_device)
        return DIERR_NOTINITIALIZED;
    return m_device->GetDeviceState(sizeof(m_state[0]), &m_state[frame]);
}

// 1800959B0
void DirectInputMouse::UpdateDeviceIdleState(uint32 frame) { memset(&m_state[frame], 0, sizeof(m_state[frame])); }

// 1800959D0
bool DirectInputMouse::IsIdle() const {
    const DIMOUSESTATE2& state = m_state[m_currentFrame];
    for (uint64 i = 0; i < MOUSE_BUTTON_COUNT; ++i) {
        if (state.rgbButtons[i] & 0x80)
            return false;
    }
    auto isStill = [](long axis) { return (axis < 0 ? -axis : axis) < 2; };
    return isStill(state.lX) && isStill(state.lY) && isStill(state.lZ);
}

// 180095A30
float DirectInputMouse::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    const DIMOUSESTATE2& state = m_state[m_currentFrame ^ (frame != InputDriver::FI_CURRENT_FRAME ? 1 : 0)];
    if (inputIndex < MOUSE_BUTTON_COUNT)
        return state.rgbButtons[inputIndex] & 0x80 ? 1.0f : 0.0f;
    switch (inputIndex) {
    case MOUSE_X_AXIS:
        return static_cast<float>(state.lX) * m_axisScale;
    case MOUSE_Y_AXIS:
        return static_cast<float>(state.lY) * m_axisScale;
    case MOUSE_WHEEL:
        return static_cast<float>(state.lZ) * (1.0f / 120.0f);  // WHEEL_DELTA
    case MOUSE_POSITION_X:
        return m_positionX;
    case MOUSE_POSITION_Y:
        return m_positionY;
    }
    return 0.0f;
}

// 180095AD0
const WCHAR* DirectInputMouse::_GetInputName(unsigned char inputIndex) {
    uint32 offset;
    if (inputIndex < MOUSE_BUTTON_COUNT) {
        offset = __builtin_offsetof(DIMOUSESTATE2, rgbButtons) + inputIndex;
    } else {
        switch (inputIndex) {
        case MOUSE_X_AXIS:
            offset = __builtin_offsetof(DIMOUSESTATE2, lX);
            break;
        case MOUSE_Y_AXIS:
            offset = __builtin_offsetof(DIMOUSESTATE2, lY);
            break;
        case MOUSE_WHEEL:
            offset = __builtin_offsetof(DIMOUSESTATE2, lZ);
            break;
        case MOUSE_POSITION_X:
            return FC4_WIDE("MousePosX");
        case MOUSE_POSITION_Y:
            return FC4_WIDE("MousePosY");
        default:
            return FC4_WIDE("");
        }
    }
    if (!m_device)
        return FC4_WIDE("");
    MouseInputInfo.dwSize = sizeof(MouseInputInfo);
    if (m_device->GetObjectInfo(&MouseInputInfo, offset, DIPH_BYOFFSET) < 0)
        return FC4_WIDE("");
    if (inputIndex < MOUSE_BUTTON_COUNT)
        FixDirectInputButtonIndex(MouseInputName, 261, MouseInputInfo.tszName, inputIndex + 1);
    else
        CopyString(MouseInputName, 261, MouseInputInfo.tszName);
    return MouseInputName;
}

// 180095C40
long DirectInputMouse::GetInputIndex(SpecificInput specificInput) {
    if (specificInput == SPECIFIC_INPUT_OK)
        return MOUSE_BUTTON_1;
    if (specificInput == SPECIFIC_INPUT_CANCEL)
        return MOUSE_BUTTON_4;
    return -1;
}

// 180095C60
long DirectInputMouse::GetLowLevelInputIndex(unsigned char inputIndex) {
    return inputIndex < MOUSE_INPUT_COUNT ? inputIndex : 0;
}

// 180095C70
unsigned char DirectInputMouse::GetInputCount() { return MOUSE_INPUT_COUNT; }

// 180095C80
InputType DirectInputMouse::GetInputType(unsigned char inputIndex) {
    if (inputIndex < MOUSE_BUTTON_COUNT)
        return INPUT_TYPE_BUTTON;
    if (inputIndex <= MOUSE_WHEEL)
        return INPUT_TYPE_AXIS;
    return inputIndex < MOUSE_INPUT_COUNT ? INPUT_TYPE_POSITION : INPUT_TYPE_INVALID;
}

// 180095CA0
float DirectInputMouse::GetInputAnalogThreshold(unsigned char inputIndex) {
    switch (inputIndex) {
    case MOUSE_X_AXIS:
    case MOUSE_Y_AXIS:
        return 20.0f;
    case MOUSE_POSITION_X:
    case MOUSE_POSITION_Y:
        return 1.0f;
    }
    return HID_PRESSED_ANALOG_THRESHOLD;
}

// 180095CD0
bool DirectInputMouse::HasThereBeenAnyKeyInput() {
    const DIMOUSESTATE2& previous = m_state[m_currentFrame ^ 1];
    const DIMOUSESTATE2& current = m_state[m_currentFrame];
    for (uint64 i = 0; i < MOUSE_BUTTON_COUNT; ++i) {
        if (current.rgbButtons[i] && !previous.rgbButtons[i])
            return true;
    }
    return false;
}
}  // namespace HID
