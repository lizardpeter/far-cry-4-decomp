#include "code/engineservices/input/hid/hidxinputdriver.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(float, OriginalGetInputValue, "?GetInputValue@XInputDriver@HID@@AEAAMKEW4FrameIndex@InputDriver@2@@Z",
             HID::XInputDriver* self, uint32 deviceId, unsigned char inputIndex, HID::InputDriver::FrameIndex frame);

namespace HID {
// P0023. 18009F7B0  hidxinputdriver.cpp:588
// The sticks of XInput pads work over their whole range, as in the Xbox 360 build. The original has a dead zone of 32767,
// so that only a stick pushed past that circle counted. The action map's own dead zones still apply.
float XInputDriver::GetInputValue(uint32 deviceId, unsigned char inputIndex, FrameIndex frame) {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    if (!device || inputIndex < LEFT_STICK_X || inputIndex > RIGHT_STICK_Y)
        return OriginalGetInputValue(this, deviceId, inputIndex, frame);
    uint32 state = device->m_CurrentStateIndex ^ (frame != FI_CURRENT_FRAME ? 1 : 0);
    int value = (&device->m_State[state].Gamepad.sThumbLX)[inputIndex - LEFT_STICK_X];
    return NormalizeSignedInput(value, 0, 0x7fff);
}
}  // namespace HID
