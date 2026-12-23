// HID::DirectInputJoystick and HID::DirectInputGameController. The original's symbols carry no path for this file: this
// one is ours.
#include "code/platforms/windows/engineservices/input/hid/directinputjoystick.h"
#include "code/engineservices/input/hid/hidinputmanager.h"

// 182CCD8B0  A static of _GetInputName in the original, hence its symbol.
WCHAR JoystickInputName[261] __asm__("?InputName@?CF@??_GetInputName@DirectInputJoystick@HID@@UEAAPEBGE@Z@4PAGA");

namespace HID {
// 18009B520
bool DirectInputJoystick::Setup(IDirectInput8W* directInput) {
    if (!DirectInputDevice::Setup(directInput) || !m_device)
        return false;
    if (m_device->SetDataFormat(&c_dfDIJoystick) < 0) {
        ReleaseDevice();
        return false;
    }
    DIDEVICEOBJECTINSTANCEW info;
    info.dwSize = sizeof(info);
    auto has = [&](uint64 offset) {
        return m_device->GetObjectInfo(&info, static_cast<uint32>(offset), DIPH_BYOFFSET) >= 0;
    };
    m_hasSlider[0] = has(__builtin_offsetof(DIJOYSTATE, rglSlider[0]));
    m_hasSlider[1] = has(__builtin_offsetof(DIJOYSTATE, rglSlider[1]));
    m_hasAxis[0] = has(__builtin_offsetof(DIJOYSTATE, lX));
    m_hasAxis[1] = has(__builtin_offsetof(DIJOYSTATE, lY));
    m_hasAxis[2] = has(__builtin_offsetof(DIJOYSTATE, lZ));
    m_hasAxis[3] = has(__builtin_offsetof(DIJOYSTATE, lRx));
    m_hasAxis[4] = has(__builtin_offsetof(DIJOYSTATE, lRy));
    m_hasAxis[5] = has(__builtin_offsetof(DIJOYSTATE, lRz));
    PreCacheInputNames(GetInputCount());
    m_isValid = true;
    return true;
}

// 180095D30
void DirectInputJoystick::ResetState(bool resetIdleTime) {
    m_currentFrame = 0;
    if (resetIdleTime)
        m_idleTime = 0.0f;
    memset(m_state, 0, sizeof(m_state));
}

// 180098FE0
bool DirectInputJoystick::Acquire(HWND window, bool acquireMouse) {
    if (m_isAcquired)
        return true;
    if (!m_device)
        return false;
    if (m_device->SetCooperativeLevel(nullptr, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND) < 0) {
        ReleaseDevice();
        return false;
    }
    return DirectInputDevice::Acquire(window, acquireMouse);
}

// 180099070  Read in the background, so the focus is checked here.
long DirectInputJoystick::UpdateDeviceState(uint32 frame) {
    if (!m_device)
        return DIERR_NOTINITIALIZED;
    if (!InputManager::ms_instance->HasFocus()) {
        memset(&m_state[frame], 0, sizeof(m_state[frame]));
        return DIERR_INPUTLOST;
    }
    return m_device->GetDeviceState(sizeof(m_state[0]), &m_state[frame]);
}

// 180095D60
void DirectInputJoystick::UpdateDeviceIdleState(uint32 frame) { memset(&m_state[frame], 0, sizeof(m_state[frame])); }

// 180095D80
bool DirectInputJoystick::IsIdle() const {
    const DIJOYSTATE& state = m_state[m_currentFrame];
    for (uint64 i = 0; i < BUTTON_COUNT; ++i) {
        if (state.rgbButtons[i] & 0x80)
            return false;
    }
    for (uint64 i = 0; i < 4; ++i) {
        if (static_cast<unsigned short>(state.rgdwPOV[i]) != 0xffff)
            return false;
    }
    return true;
}

// Our name: inlined twice. `value` is 0xffff at rest for a trigger, 0x8000 for a stick.
__forceinline float DirectInputJoystick::GetSliderValue(uint32 slider, int value) {
    if (m_isSliderRestUnknown[slider]) {
        m_isSliderRestUnknown[slider] = false;
        m_isSliderCentered[slider] = InputDriver::NormalizeSignedInput(value - 0x8000, 0x1555, 0x7fff) == 0.0f;
    }
    if (m_isSliderCentered[slider])
        return InputDriver::NormalizeSignedInput(value - 0x8000, 0x1555, 0x7fff);
    return InputDriver::NormalizeSignedInput(value, 0x7ff, 0xffff);
}

// 1800A52B0
float DirectInputJoystick::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    const DIJOYSTATE& state = m_state[m_currentFrame ^ (frame != InputDriver::FI_CURRENT_FRAME ? 1 : 0)];
    if (inputIndex < BUTTON_COUNT)
        return state.rgbButtons[inputIndex] & 0x80 ? 1.0f : 0.0f;
    if (inputIndex < SLIDER_0) {
        int hat = (inputIndex - HAT_FIRST) / 4;
        uint32 direction = static_cast<uint32>((inputIndex - HAT_FIRST) % 4);
        uint32 angle = static_cast<unsigned short>(state.rgdwPOV[hat]);  // clockwise from up, in 1/100 degree
        if (angle == 0xffff)
            return 0.0f;
        // a diagonal presses both of its neighbours
        return direction == ((angle / 9000) & 3) || direction == (((angle + 4500) / 9000) & 3) ? 1.0f : 0.0f;
    }
    if (inputIndex == SLIDER_0)
        return m_hasSlider[0] ? GetSliderValue(0, 0xffff - state.rglSlider[0]) : 0.0f;
    if (inputIndex == SLIDER_1)
        return m_hasSlider[1] ? GetSliderValue(1, 0xffff - state.rglSlider[1]) : 0.0f;

    if (inputIndex >= INPUT_COUNT || !m_hasAxis[inputIndex - AXIS_X])
        return 0.0f;
    int value = 0;
    switch (inputIndex) {
    case AXIS_X:
        value = state.lX;
        break;
    case AXIS_Y:
        value = 0xffff - state.lY;
        break;
    case AXIS_Z:
        value = state.lZ;
        break;
    case AXIS_RX:
        value = state.lRx;
        break;
    case AXIS_RY:
        value = 0xffff - state.lRy;
        break;
    case AXIS_RZ:
        value = state.lRz;
        break;
    }
    return InputDriver::NormalizeSignedInput(value - 0x8000, 0x1555, 0x7fff);
}

// 180095DE0
const WCHAR* DirectInputJoystick::_GetInputName(unsigned char inputIndex) {
    uint64 offset = 0;
    if (inputIndex < BUTTON_COUNT) {
        offset = __builtin_offsetof(DIJOYSTATE, rgbButtons) + inputIndex;
    } else if (inputIndex < SLIDER_0) {
        offset = __builtin_offsetof(DIJOYSTATE, rgdwPOV) + (inputIndex - HAT_FIRST) / 4 * sizeof(uint32);
    } else {
        switch (inputIndex) {
        case SLIDER_0:
            offset = __builtin_offsetof(DIJOYSTATE, rglSlider[0]);
            break;
        case SLIDER_1:
            offset = __builtin_offsetof(DIJOYSTATE, rglSlider[1]);
            break;
        case AXIS_X:
            offset = __builtin_offsetof(DIJOYSTATE, lX);
            break;
        case AXIS_Y:
            offset = __builtin_offsetof(DIJOYSTATE, lY);
            break;
        case AXIS_Z:
            offset = __builtin_offsetof(DIJOYSTATE, lZ);
            break;
        case AXIS_RX:
            offset = __builtin_offsetof(DIJOYSTATE, lRx);
            break;
        case AXIS_RY:
            offset = __builtin_offsetof(DIJOYSTATE, lRy);
            break;
        case AXIS_RZ:
            offset = __builtin_offsetof(DIJOYSTATE, lRz);
            break;
        default:
            return FC4_WIDE("");
        }
    }
    if (!m_device)
        return FC4_WIDE("");
    DIDEVICEOBJECTINSTANCEW info;
    info.dwSize = sizeof(info);
    if (m_device->GetObjectInfo(&info, static_cast<uint32>(offset), DIPH_BYOFFSET) < 0)
        return FC4_WIDE("");
    if (inputIndex < BUTTON_COUNT)
        FixDirectInputButtonIndex(JoystickInputName, 261, info.tszName, inputIndex + 1);
    else
        CopyString(JoystickInputName, 261, info.tszName);
    return JoystickInputName;
}

// 180095F90
long DirectInputJoystick::GetInputIndex(SpecificInput specificInput) {
    if (specificInput == SPECIFIC_INPUT_OK)
        return 0;
    if (specificInput == SPECIFIC_INPUT_CANCEL)
        return 1;
    return -1;
}

// 180095FB0
long DirectInputJoystick::GetLowLevelInputIndex(unsigned char inputIndex) {
    return inputIndex < INPUT_COUNT ? inputIndex : -1;
}

// 180095FC0
unsigned char DirectInputJoystick::GetInputCount() { return INPUT_COUNT; }

// 180095FD0
InputType DirectInputJoystick::GetInputType(unsigned char inputIndex) {
    if (inputIndex < SLIDER_0)
        return INPUT_TYPE_BUTTON;
    if (inputIndex > SLIDER_1)
        return inputIndex < INPUT_COUNT ? INPUT_TYPE_AXIS : INPUT_TYPE_INVALID;
    uint32 slider = inputIndex - SLIDER_0;
    if (m_isSliderRestUnknown[slider])
        GetInputValue(inputIndex, InputDriver::FI_CURRENT_FRAME);  // finds out
    return m_isSliderCentered[slider] ? INPUT_TYPE_AXIS : INPUT_TYPE_TRIGGER;
}

// 180096060
float DirectInputJoystick::GetInputAnalogThreshold(unsigned char) { return HID_PRESSED_ANALOG_THRESHOLD; }

// 180096070
bool DirectInputJoystick::HasThereBeenAnyKeyInput() {
    const DIJOYSTATE& previous = m_state[m_currentFrame ^ 1];
    const DIJOYSTATE& current = m_state[m_currentFrame];
    for (uint64 i = 0; i < BUTTON_COUNT; ++i) {
        if (current.rgbButtons[i] && !previous.rgbButtons[i])
            return true;
    }
    return false;
}

// Our name: inlined in the constructor.
__forceinline void DirectInputGameController::SetSliderRest(unsigned short input, bool centered) {
    switch (static_cast<unsigned char>(input)) {
    case SLIDER_0:
        m_isSliderCentered[0] = centered;
        m_isSliderRestUnknown[0] = false;
        break;
    case SLIDER_1:
        m_isSliderCentered[1] = centered;
        m_isSliderRestUnknown[1] = false;
        break;
    }
}

// 1800990F0
DirectInputGameController::DirectInputGameController(const Xbox360GamepadMapping& mapping, const GUID& instanceGuid,
                                                     const GUID& productGuid, unsigned char deviceType)
    : DirectInputJoystick(instanceGuid, productGuid, deviceType), m_mapping(mapping) {
    m_gameControllerIndex = m_NextGameControllerIndex < 7 ? m_NextGameControllerIndex++ : -1;
    for (unsigned short input : m_mapping.m_buttons)
        SetSliderRest(input, false);
    for (unsigned short input : m_mapping.m_triggers)
        SetSliderRest(input, false);
    for (unsigned short input : m_mapping.m_axes)
        SetSliderRest(input, true);
}

// 180096100
DeviceSpecificType DirectInputGameController::GetSpecificType() const { return m_mapping.m_specificType; }

// 1800A5690
float DirectInputGameController::GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) {
    if (inputIndex >= INPUT_COUNT)
        return 0.0f;
    unsigned short input = GetMappedInput(inputIndex);
    float value = DirectInputJoystick::GetInputValue(static_cast<unsigned char>(input), frame);
    if (input & NEGATE)
        value = -value;
    if (input & SIGNED_TO_UNSIGNED)
        value = (value + 1.0f) * 0.5f;
    if (input & UNSIGNED_TO_SIGNED)
        value = value * 2.0f - 1.0f;
    if (input & POSITIVE_ONLY && value < 0.0f)
        value = 0.0f;
    if (input & NEGATIVE_ONLY && value > 0.0f)
        value = 0.0f;
    return value;
}

// 180096110
const WCHAR* DirectInputGameController::_GetInputName(unsigned char inputIndex) {
    if (inputIndex >= INPUT_COUNT)
        return FC4_WIDE("");
    return DirectInputJoystick::_GetInputName(static_cast<unsigned char>(GetMappedInput(inputIndex)));
}

// 180096130
long DirectInputGameController::GetInputIndex(SpecificInput specificInput) {
    if (specificInput == SPECIFIC_INPUT_OK)
        return 10;
    if (specificInput == SPECIFIC_INPUT_CANCEL)
        return 11;
    return -1;
}

// 180096150
long DirectInputGameController::GetLowLevelInputIndex(unsigned char inputIndex) {
    return inputIndex < INPUT_COUNT ? static_cast<unsigned char>(GetMappedInput(inputIndex)) : -1;
}

// 180096170
unsigned char DirectInputGameController::GetInputCount() { return INPUT_COUNT; }

// 180096180
InputType DirectInputGameController::GetInputType(unsigned char inputIndex) {
    if (inputIndex < 14)
        return INPUT_TYPE_BUTTON;
    if (inputIndex < 16)
        return INPUT_TYPE_TRIGGER;
    return inputIndex < INPUT_COUNT ? INPUT_TYPE_AXIS : INPUT_TYPE_INVALID;
}
}  // namespace HID
