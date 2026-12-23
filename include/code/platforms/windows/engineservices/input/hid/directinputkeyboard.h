#pragma once
#include "code/platforms/windows/engineservices/input/hid/directinputdevice.h"

namespace HID {
// Input indices are USB HID usages (HID::KeyboardInput).
class DirectInputKeyboard : public DirectInputDevice {
public:
    DirectInputKeyboard(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType)
        : DirectInputDevice(instanceGuid, productGuid, deviceType) {}
    bool Setup(IDirectInput8W* directInput) override;
    void ResetState(bool resetIdleTime) override;
    DeviceType GetType() const override { return DEVICE_TYPE_KEYBOARD; }
    DeviceSpecificType GetSpecificType() const override { return DEVICE_SPECIFIC_TYPE_GENERIC; }
    bool Acquire(HWND window, bool acquireMouse) override;
    bool IsIdle() const override;
    float GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) override;
    const WCHAR* _GetInputName(unsigned char inputIndex) override;
    unsigned char GetInputCount() override { return INVALID_INPUT_INDEX; }
    InputType GetInputType(unsigned char inputIndex) override;
    long GetInputIndex(SpecificInput specificInput) override;
    long GetLowLevelInputIndex(unsigned char inputIndex) override;
    float GetInputAnalogThreshold(unsigned char inputIndex) override;
    bool HasThereBeenAnyKeyInput() override;

private:
    long UpdateDeviceState(uint32 frame) override;
    void UpdateDeviceIdleState(uint32 frame) override;

    unsigned char m_state[2][256];  // by DIK code; 0x80 is down
};
FC4_SIZE(DirectInputKeyboard, 0xA40);
}  // namespace HID
