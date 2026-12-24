// code/engineservices/input/hid/hidxinputdriver.cpp. Not here yet: the constructor and destructor.
#include "code/engineservices/input/hid/hidxinputdriver.h"
#include "code/engineservices/input/hid/hidinputmanager.h"

// 182CCDC08, 182CCDC18  A static of GetDeviceProductGUID in the original and its guard, hence their symbols.
HID::GUID Xbox360GamepadProductGUID __asm__(
    "?Xbox360GamepadProductGUID@?4??GetDeviceProductGUID@XInputDriver@HID@@UEBAAEBVGUID@3@K@Z@4V43@B");
unsigned int Xbox360GamepadProductGUIDGuard __asm__(
    "?$S7@?4??GetDeviceProductGUID@XInputDriver@HID@@UEBAAEBVGUID@3@K@Z@4IA");

namespace HID {
// 1800A5D70  hidxinputdriver.cpp:121  Of the pads that are used, the one with the lowest number becomes the device.
void XInputDriver::Update(float deltaTime, EventHandler*) {
    if (!InputManager::Get()->HasFocus()) {
        m_Rumble.Update(0.0f, m_Device[m_currentDevice].m_IdleTime, m_Device[m_currentDevice].m_IsConnected);
        UpdateRumbleInternal();
        for (CXInputDeviceInfo& device : m_Device) {
            if (device.m_IsConnected) {
                device.m_CurrentStateIndex ^= 1;
                memset(&device.m_State[device.m_CurrentStateIndex], 0, sizeof(device.m_State[0]));
            }
        }
        return;
    }

    uint32 used = m_currentDevice;
    for (unsigned short i = MAX_DEVICES; i-- != 0;) {
        CXInputDeviceInfo& device = m_Device[i];
        uint32 next = device.m_CurrentStateIndex ^ 1;
        _XINPUT_STATE& state = device.m_State[next];
        if (XInputGetState(i, &state) != 0) {
            device.m_IsConnected = false;
            memset(&state, 0, sizeof(state));
            device.m_IdleTime = 0.0f;
            continue;
        }
        device.m_CurrentStateIndex = next;
        if (!device.m_IsConnected) {
            if (XInputGetCapabilities(i, 0, &device.m_Capabilities) == 0) {
                device.m_State[next ^ 1] = state;
                device.m_IsConnected = true;
                device.m_IdleTime = 0.0f;
            }
        } else if (IsDeviceIdle(state)) {
            device.m_IdleTime += deltaTime;
        } else {
            device.m_IdleTime = 0.0f;
            used = i;
        }
    }
    if (used != m_currentDevice) {
        SwitchOffRumble(m_currentDevice);
        m_currentDevice = used;
        SwitchOnRumble(used);
    }
    m_Rumble.Update(deltaTime, m_Device[m_currentDevice].m_IdleTime, m_Device[m_currentDevice].m_IsConnected);
    UpdateRumbleInternal();
}

// The inlined PushBack of ndVector<uint32>, which the original has nowhere out of line. Ours.
struct XInputDeviceIds : ndVector<uint32> {
    __forceinline void Add(uint32 id) { *MoreItems(End(), 1) = id; }
};

// 1800A2750  hidxinputdriver.cpp:244, shared with PCOrbisGamepadDriver
void XInputDriver::GetAllDeviceIds(ndVector<uint32>& deviceIds) const {
    static_cast<XInputDeviceIds&>(deviceIds).Add(1);
}

// 180097E50  hidxinputdriver.cpp:260
DeviceType XInputDriver::GetDeviceType(uint32) const {
    if (const CXInputDeviceInfo* device = GetInputDeviceInfo()) {
        switch (device->m_Capabilities.Type) {
        case 0:
        case 1:  // XINPUT_DEVTYPE_GAMEPAD
        case 3:  // Xbox 360 only, as is the keyboard
            return DEVICE_TYPE_GAME_CONTROLLER;
        case 2:
            return DEVICE_TYPE_KEYBOARD;
        }
    }
    return DEVICE_TYPE_UNKNOWN;
}

// 180099C90  hidxinputdriver.cpp:296
DeviceSubType XInputDriver::GetDeviceSubType(uint32) const {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    if (!device || device->m_Capabilities.Type == 2)
        return DEVICE_SUB_TYPE_DEFAULT;
    if (device->m_Capabilities.Type == 3)
        return DEVICE_SUB_TYPE_BIG_BUTTON;
    switch (device->m_Capabilities.SubType) {  // XINPUT_DEVSUBTYPE_...
    case 1:
        return DEVICE_SUB_TYPE_GAMEPAD;
    case 2:
        return DEVICE_SUB_TYPE_WHEEL;
    case 3:
        return DEVICE_SUB_TYPE_ARCADE_STICK;
    case 4:
        return DEVICE_SUB_TYPE_FLIGHT_STICK;
    case 5:
        return DEVICE_SUB_TYPE_DANCEPAD;
    case 6:
        return DEVICE_SUB_TYPE_GUITAR;
    case 7:
        return DEVICE_SUB_TYPE_GUITAR_ALTERNATE;
    case 8:
        return DEVICE_SUB_TYPE_DRUM_KIT;
    }
    return DEVICE_SUB_TYPE_DEFAULT;
}

// 180099D50  hidxinputdriver.cpp:360
DeviceSpecificType XInputDriver::GetDeviceSpecificType(uint32) const {
    return GetInputDeviceInfo() ? DEVICE_SPECIFIC_TYPE_XBOX360GAMEPAD : DEVICE_SPECIFIC_TYPE_INVALID;
}

// 180097EA0  hidxinputdriver.cpp:385
uint64 XInputDriver::GetDeviceUserProfileId(uint32) const {
    return GetInputDeviceInfo() ? static_cast<unsigned short>(m_currentDevice) : ~0ull;
}

// 180097EE0  hidxinputdriver.cpp:408
const GUID& XInputDriver::GetDeviceGUID(uint32) const {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    return device ? device->m_GUID : GUID::Null;
}

// 180099D90  hidxinputdriver.cpp:425
const GUID& XInputDriver::GetDeviceProductGUID(uint32) const {
    if (!GetInputDeviceInfo())
        return GUID::Null;
    if (!(Xbox360GamepadProductGUIDGuard & 1)) {
        Xbox360GamepadProductGUIDGuard |= 1;
        Xbox360GamepadProductGUID.Setup("028E045E-0000-0000-0000-504944564944");
    }
    return Xbox360GamepadProductGUID;
}

// 180097F10  hidxinputdriver.cpp:448
const WCHAR* XInputDriver::GetDeviceName(uint32) const {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    if (!device)
        return FC4_WIDE("");
    if (device->m_Capabilities.Type == 2)
        return FC4_WIDE("Keyboard");
    if (device->m_Capabilities.Type == 3)
        return FC4_WIDE("Big Button Pad");
    switch (device->m_Capabilities.SubType) {
    case 1:
        return FC4_WIDE("Xbox 360 Controller for Windows");
    case 2:
        return FC4_WIDE("Wheel");
    case 3:
        return FC4_WIDE("Arcade Joystick");
    case 4:
        return FC4_WIDE("Joystick");
    case 5:
        return FC4_WIDE("Dance Pad");
    case 6:
    case 7:
        return FC4_WIDE("Guitar Controller");
    case 8:
        return FC4_WIDE("Drum Kit");
    }
    return FC4_WIDE("");
}

// 180097FE0  hidxinputdriver.cpp:522
float XInputDriver::GetDeviceIdleTime(uint32) const {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    return device ? device->m_IdleTime : -1.0f;
}

// 180098020  hidxinputdriver.cpp:539
unsigned char XInputDriver::GetInputCount(uint32) { return GetInputDeviceInfo() ? INPUT_COUNT : 0; }

// 180098050  hidxinputdriver.cpp:551
InputType XInputDriver::GetInputType(uint32, unsigned char inputIndex) {
    if (!GetInputDeviceInfo())
        return INPUT_TYPE_INVALID;
    if (inputIndex < BUTTON_COUNT)
        return INPUT_TYPE_BUTTON;
    if (inputIndex <= RIGHT_TRIGGER)
        return INPUT_TYPE_TRIGGER;
    return inputIndex < INPUT_COUNT ? INPUT_TYPE_AXIS : INPUT_TYPE_INVALID;
}

// 1800A2C10  hidxinputdriver.cpp:584
float XInputDriver::GetInputValue(uint32 deviceId, unsigned char inputIndex) {
    return GetInputValue(deviceId, inputIndex, FI_CURRENT_FRAME);
}

// hidinputdriver.cpp:126, expanded in place on PC. 0 while the vector (value, other) is no longer than `deadZone`.
static __forceinline float NormalizeSignedVectorInput(int value, int other, int deadZone, int maximum) {
    // Unsigned, since (-32768, -32768) overflows and then counts as within; clang would assume that it can't.
    uint32 length = static_cast<uint32>(value * value) + static_cast<uint32>(other * other);
    if (static_cast<int>(length) <= deadZone * deadZone)
        return 0.0f;
    float normalized = static_cast<float>(value) * (1.0f / static_cast<float>(maximum));
    return normalized < -1.0f ? -1.0f : normalized;
}

// 182C12EA0  hidxinputdriver.cpp:869  XINPUT_GAMEPAD_... of each button.
__forceinline uint32 XInputDriver::GetButtonMask(unsigned short button) {
    static const uint32 ButtonMask[BUTTON_COUNT] = {0x1,   0x2,   0x4,    0x8,    0x10,   0x20,  0x40,
                                                    0x80,  0x100, 0x200,  0x1000, 0x2000, 0x4000, 0x8000};
    return button < BUTTON_COUNT ? ButtonMask[button] : 0;
}

// 18009F7B0  hidxinputdriver.cpp:588  The sticks' dead zone is their whole range: only what lies outside the circle of
// radius 32767 counts, which a stick hardly reaches. The Xbox 360 build has 0 there.
float XInputDriver::GetInputValue(uint32, unsigned char inputIndex, FrameIndex frame) {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    if (!device)
        return 0.0f;
    uint32 state = device->m_CurrentStateIndex ^ (frame != FI_CURRENT_FRAME ? 1 : 0);
    const _XINPUT_GAMEPAD& pad = device->m_State[state].Gamepad;
    if (inputIndex < BUTTON_COUNT)
        return GetButtonMask(inputIndex) & pad.wButtons ? 1.0f : 0.0f;
    switch (inputIndex) {
    case LEFT_TRIGGER:
        return NormalizeSignedInput(pad.bLeftTrigger, 0, 0xff);
    case RIGHT_TRIGGER:
        return NormalizeSignedInput(pad.bRightTrigger, 0, 0xff);
    case LEFT_STICK_X:
        return NormalizeSignedVectorInput(pad.sThumbLX, pad.sThumbLY, 0x7fff, 0x7fff);
    case LEFT_STICK_Y:
        return NormalizeSignedVectorInput(pad.sThumbLY, pad.sThumbLX, 0x7fff, 0x7fff);
    case RIGHT_STICK_X:
        return NormalizeSignedVectorInput(pad.sThumbRX, pad.sThumbRY, 0x7fff, 0x7fff);
    case RIGHT_STICK_Y:
        return NormalizeSignedVectorInput(pad.sThumbRY, pad.sThumbRX, 0x7fff, 0x7fff);
    }
    return 0.0f;
}

// 1800980A0  hidxinputdriver.cpp:650
const WCHAR* XInputDriver::GetInputName(uint32, unsigned char inputIndex) {
    static const WCHAR* const InputName[INPUT_COUNT] = {  // 182C12E00
        FC4_WIDE("D-pad up"), FC4_WIDE("D-pad down"), FC4_WIDE("D-pad left"), FC4_WIDE("D-pad right"),
        FC4_WIDE("START"), FC4_WIDE("BACK"), FC4_WIDE("left stick button"), FC4_WIDE("right stick button"),
        FC4_WIDE("LB"), FC4_WIDE("RB"),
        FC4_WIDE("A"), FC4_WIDE("B"), FC4_WIDE("X"), FC4_WIDE("Y"), FC4_WIDE("LT"), FC4_WIDE("RT"),
        FC4_WIDE("left stick x-axis"), FC4_WIDE("left stick y-axis"), FC4_WIDE("right stick x-axis"),
        FC4_WIDE("right stick y-axis"),
    };
    return GetInputDeviceInfo() && inputIndex < INPUT_COUNT ? InputName[inputIndex] : FC4_WIDE("");
}

// 1800980E0  hidxinputdriver.cpp:701
long XInputDriver::GetInputIndex(uint32, SpecificInput specificInput) {
    if (GetInputDeviceInfo()) {
        if (specificInput == SPECIFIC_INPUT_OK)
            return BUTTON_A;
        if (specificInput == SPECIFIC_INPUT_CANCEL)
            return BUTTON_B;
    }
    return -1;
}

// 180098120  hidxinputdriver.cpp:731
long XInputDriver::GetLowLevelInputIndex(uint32, unsigned char inputIndex) {
    return GetInputDeviceInfo() && inputIndex < INPUT_COUNT ? inputIndex : -1;
}

// 18009F950  hidxinputdriver.cpp:754
bool XInputDriver::IsButtonDown(uint32 deviceId, unsigned char inputIndex, TestMode testMode, FrameIndex frame) {
    switch (testMode) {
    case TM_ABSOLUTE:
        return __builtin_fabsf(GetInputValue(deviceId, inputIndex, frame)) >= HID_PRESSED_ANALOG_THRESHOLD;
    case TM_NEGATIVE:
        return GetInputValue(deviceId, inputIndex, frame) <= -HID_PRESSED_ANALOG_THRESHOLD;
    case TM_POSITIVE:
        return GetInputValue(deviceId, inputIndex, frame) >= HID_PRESSED_ANALOG_THRESHOLD;
    }
    return false;
}

// 180098150  hidxinputdriver.cpp:781
bool XInputDriver::IsGameController(uint32) const { return GetInputDeviceInfo() != nullptr; }

// 180098190  hidxinputdriver.cpp:791
void XInputDriver::ClearDeviceInput(uint32) {
    if (CXInputDeviceInfo* device = GetInputDeviceInfo())
        memset(device->m_State, 0, sizeof(device->m_State));
}

// 1800981E0  hidxinputdriver.cpp:810  Fractions of the range; more than INPUT_COUNT would write past the end.
void XInputDriver::SetDeadzone(float* deadzones, long count) {
    for (long long i = 0; i < count; ++i)
        m_deadzone[i] = static_cast<int>(deadzones[i] * 32767.0f);
    m_deadzone[LEFT_TRIGGER] /= 0xff;
    m_deadzone[RIGHT_TRIGGER] /= 0xff;
}

// 1800982F0  hidxinputdriver.cpp:830
bool XInputDriver::IsDeviceIdle(const _XINPUT_STATE& state) {
    auto isResting = [](short axis, int deadZone) { return axis <= deadZone && axis >= -deadZone; };
    const _XINPUT_GAMEPAD& pad = state.Gamepad;
    return !pad.wButtons && pad.bLeftTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD &&
           pad.bRightTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD &&
           isResting(pad.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) &&
           isResting(pad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) &&
           isResting(pad.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE) &&
           isResting(pad.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
}

// 18009F9C0  hidxinputdriver.cpp:902
void XInputDriver::StartRumble(uint32, unsigned char channel, const CSmartPtr<IRumbleController>& controller,
                               float duration, float fadeIn, float fadeOut) {
    if (GetInputDeviceInfo())
        m_Rumble.StartRumble(channel, controller, duration, fadeIn, fadeOut);
}

// 1800A5F80  hidxinputdriver.cpp:921
void XInputDriver::StopRumble(uint32, unsigned char channel, float fadeOut) {
    if (!GetInputDeviceInfo())
        return;
    m_Rumble.StopRumble(channel, fadeOut);
    UpdateRumbleInternal();
}

// 180098360  hidxinputdriver.cpp:943
void XInputDriver::PauseRumble(uint32) {
    if (GetInputDeviceInfo())
        m_Rumble.PauseRumble();
}

// 180098390  hidxinputdriver.cpp:962
void XInputDriver::ResumeRumble(uint32) {
    if (GetInputDeviceInfo())
        m_Rumble.ResumeRumble();
}

// 1800A5FD0  hidxinputdriver.cpp:981
void XInputDriver::UpdateRumble() {
    m_Rumble.Update(0.0f, m_Device[m_currentDevice].m_IdleTime, m_Device[m_currentDevice].m_IsConnected);
    UpdateRumbleInternal();
}

// 1800A2C20  Only a pad that reports both motors rumbles.
void XInputDriver::UpdateRumbleInternal() {
    const CXInputDeviceInfo& device = m_Device[m_currentDevice];
    if (!device.m_IsConnected || !device.m_IsRumbleOn || !device.m_Capabilities.Vibration.wLeftMotorSpeed ||
        !device.m_Capabilities.Vibration.wRightMotorSpeed)
        return;
    auto toSpeed = [](float amplitude) {
        int speed = static_cast<int>(amplitude * 65535.0f);
        return static_cast<unsigned short>(speed < 0 ? 0 : speed > 0xffff ? 0xffff : speed);
    };
    _XINPUT_VIBRATION vibration;
    vibration.wLeftMotorSpeed = toSpeed(m_Rumble.GetLowFrequencyAmplitude());
    vibration.wRightMotorSpeed = toSpeed(m_Rumble.GetHiFrequencyAmplitude());
    XInputSetState(m_currentDevice, &vibration);
}

// 1800983C0
void XInputDriver::SwitchOffRumble(uint32) {
    unsigned short index = static_cast<unsigned short>(m_currentDevice);
    if (index >= MAX_DEVICES)
        return;
    m_Device[index].m_IsRumbleOn = false;
    _XINPUT_VIBRATION vibration = {};
    XInputSetState(index, &vibration);
}

// 180098400
void XInputDriver::SwitchOnRumble(uint32) {
    unsigned short index = static_cast<unsigned short>(m_currentDevice);
    if (index < MAX_DEVICES)
        m_Device[index].m_IsRumbleOn = true;
}

// 180098420
bool XInputDriver::HasThereBeenAnyKeyInput() {
    for (const CXInputDeviceInfo& device : m_Device) {
        if (device.m_State[device.m_CurrentStateIndex].Gamepad.wButtons &
            ~device.m_State[device.m_CurrentStateIndex ^ 1].Gamepad.wButtons)
            return true;
    }
    return false;
}
}  // namespace HID
