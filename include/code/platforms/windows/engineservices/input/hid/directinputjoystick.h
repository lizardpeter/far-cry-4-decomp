#pragma once
#include "code/platforms/windows/engineservices/input/hid/directinputdevice.h"

namespace HID {
// Input indices: 32 buttons, 4 hats of up, right, down and left, 2 sliders, 6 axes.
class DirectInputJoystick : public DirectInputDevice {
public:
    enum Input {
        BUTTON_COUNT = 0x20,
        HAT_FIRST = 0x20,
        SLIDER_0 = 0x30,
        SLIDER_1,
        AXIS_X,
        AXIS_Y,
        AXIS_Z,
        AXIS_RX,
        AXIS_RY,
        AXIS_RZ,
        INPUT_COUNT,
    };

    DirectInputJoystick(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType)
        : DirectInputDevice(instanceGuid, productGuid, deviceType), m_isSliderRestUnknown{true, true},
          m_isSliderCentered{}, m_hasSlider{}, m_hasAxis{} {}
    bool Setup(IDirectInput8W* directInput) override;
    void ResetState(bool resetIdleTime) override;
    DeviceType GetType() const override { return DEVICE_TYPE_GAME_CONTROLLER; }
    DeviceSpecificType GetSpecificType() const override { return DEVICE_SPECIFIC_TYPE_GENERIC; }
    bool Acquire(HWND window, bool acquireMouse) override;
    bool IsIdle() const override;
    float GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) override;
    const WCHAR* _GetInputName(unsigned char inputIndex) override;
    unsigned char GetInputCount() override;
    InputType GetInputType(unsigned char inputIndex) override;
    long GetInputIndex(SpecificInput specificInput) override;
    long GetLowLevelInputIndex(unsigned char inputIndex) override;
    float GetInputAnalogThreshold(unsigned char inputIndex) override;
    bool HasThereBeenAnyKeyInput() override;

private:
    long UpdateDeviceState(uint32 frame) override;
    void UpdateDeviceIdleState(uint32 frame) override;

protected:
    __forceinline float GetSliderValue(uint32 slider, int value);

    DIJOYSTATE m_state[2];
    // A slider may be a trigger, resting at one end, or a stick axis, resting in the middle. The first value read decides.
    bool m_isSliderRestUnknown[2];
    bool m_isSliderCentered[2];
    bool m_hasSlider[2];
    bool m_hasAxis[6];
};
FC4_SIZE(DirectInputJoystick, 0x8F0);

// A pad known by its product GUID, presented with the inputs of an Xbox 360 pad.
class DirectInputGameController : public DirectInputJoystick {
public:
    // The low byte is a DirectInputJoystick input index.
    enum InputFlags {
        NEGATE = 0x100,
        SIGNED_TO_UNSIGNED = 0x200,
        UNSIGNED_TO_SIGNED = 0x400,
        POSITIVE_ONLY = 0x800,
        NEGATIVE_ONLY = 0x1000,
    };
    struct Xbox360GamepadMapping {
        DeviceSpecificType m_specificType;
        unsigned short m_buttons[14];
        unsigned short m_triggers[2];
        unsigned short m_axes[4];
    };

    DirectInputGameController(const Xbox360GamepadMapping& mapping, const GUID& instanceGuid, const GUID& productGuid,
                              unsigned char deviceType);
    DeviceSpecificType GetSpecificType() const override;
    float GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) override;
    const WCHAR* _GetInputName(unsigned char inputIndex) override;
    unsigned char GetInputCount() override;
    InputType GetInputType(unsigned char inputIndex) override;
    long GetInputIndex(SpecificInput specificInput) override;
    long GetLowLevelInputIndex(unsigned char inputIndex) override;

    __forceinline static void ResetNextGameControllerIndex() { m_NextGameControllerIndex = 4; }  // our name

private:
    enum { INPUT_COUNT = 14 + 2 + 4 };
    __forceinline void SetSliderRest(unsigned short input, bool centered);
    __forceinline unsigned short GetMappedInput(uint32 inputIndex) const {  // the three arrays read as one
        return *(&m_mapping.m_buttons[0] + inputIndex);
    }

    FC4_EXTERN_MEMBER short m_NextGameControllerIndex;

    Xbox360GamepadMapping m_mapping;
    short m_gameControllerIndex;
};
FC4_SIZE(DirectInputGameController, 0x920);
}  // namespace HID
