// What a control binding sends: a signal and its value. (In a file of our own; the original's isn't known.)
#pragma once
#include "code/engineservices/input/hid/hidinputdevicehandle.h"

// Up to three axes, after and before curves, dead zones and sensitivity.
class CInputAxisValue {
public:
    enum { MAX_AXIS = 3 };

    __forceinline CInputAxisValue() : m_axisValue{}, m_rawAxisValue{}, m_usedAxis(0) {}
    __forceinline CInputAxisValue(float value, float raw) : m_axisValue{value}, m_rawAxisValue{raw}, m_usedAxis(1) {}
    __forceinline CInputAxisValue(float x, float y, float rawX, float rawY)
        : m_axisValue{x, y}, m_rawAxisValue{rawX, rawY}, m_usedAxis(2) {}
    __forceinline float GetAxisValue(uint32 axis) const { return axis < m_usedAxis ? m_axisValue[axis] : 0.0f; }
    __forceinline void SetAxisValue(uint32 axis, float value) {
        if (axis < m_usedAxis)
            m_axisValue[axis] = value;
    }
    __forceinline float GetRawAxisValue(uint32 axis) const { return axis < m_usedAxis ? m_rawAxisValue[axis] : 0.0f; }

    float m_axisValue[MAX_AXIS];
    float m_rawAxisValue[MAX_AXIS];
    uint32 m_usedAxis;
};

class CActionValue {
public:
    __forceinline CActionValue() : m_signal(~0u), m_isMouseInput(false) {}
    __forceinline CActionValue(uint32 signal, const CInputAxisValue& value)
        : m_signal(signal), m_axisValue(value), m_isMouseInput(false) {}

    uint32 m_signal;  // a CStringID
    CInputAxisValue m_axisValue;
    HID::CInputDeviceHandle m_deviceHandle;
    bool m_isMouseInput;
};
FC4_SIZE(CActionValue, 0x2C);
