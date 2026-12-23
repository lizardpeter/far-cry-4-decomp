#pragma once
#include "code/platforms/windows/engineservices/input/hid/directinputdevice.h"

namespace HID {
// HID::MouseInput
enum MouseInput {
    MOUSE_BUTTON_1,
    MOUSE_BUTTON_4 = 3,
    MOUSE_BUTTON_COUNT = 8,
    MOUSE_X_AXIS = 8,  // counts since the last frame
    MOUSE_Y_AXIS,
    MOUSE_WHEEL,       // notches since the last frame
    MOUSE_POSITION_X,  // of the cursor in the window, 0 to 1
    MOUSE_POSITION_Y,
    MOUSE_INPUT_COUNT,
};

class DirectInputMouse : public DirectInputDevice {
public:
    DirectInputMouse(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType)
        : DirectInputDevice(instanceGuid, productGuid, deviceType), m_clipWindow(nullptr), m_window(nullptr),
          m_cursor{static_cast<long>(0x80000000), static_cast<long>(0x80000000)}, m_positionX(0.5f), m_positionY(0.5f),
          m_axisScale(1.0f), m_width(0), m_height(0), m_isExclusive(false) {}
    bool Setup(IDirectInput8W* directInput) override;
    void ResetState(bool resetIdleTime) override;
    DeviceType GetType() const override { return DEVICE_TYPE_MOUSE; }
    DeviceSpecificType GetSpecificType() const override { return DEVICE_SPECIFIC_TYPE_GENERIC; }
    bool Acquire(HWND window, bool acquireMouse) override;
    void Unacquire(HWND window, bool keepMouse) override;
    bool IsIdle() const override;
    float GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) override;
    const WCHAR* _GetInputName(unsigned char inputIndex) override;
    unsigned char GetInputCount() override;
    InputType GetInputType(unsigned char inputIndex) override;
    long GetInputIndex(SpecificInput specificInput) override;
    long GetLowLevelInputIndex(unsigned char inputIndex) override;
    float GetInputAnalogThreshold(unsigned char inputIndex) override;
    bool IsMouseCaptured() const override;
    void SetMouseExclusive(bool exclusive, HWND window) override;
    bool HasThereBeenAnyKeyInput() override;

private:
    long UpdateDeviceState(uint32 frame) override;
    void UpdateDeviceIdleState(uint32 frame) override;
    __forceinline void ClipCursorToWindow() const;

    DIMOUSESTATE2 m_state[2];
    HWND m_clipWindow;  // the cursor is kept in this window, or in m_window without one, while m_isExclusive
    HWND m_window;
    POINT m_cursor;  // on the screen
    float m_positionX;
    float m_positionY;
    float m_axisScale;  // always 1: the PC build has no code that sets it
    int m_width;
    int m_height;
    bool m_isExclusive;
};
FC4_SIZE(DirectInputMouse, 0x898);
}  // namespace HID
