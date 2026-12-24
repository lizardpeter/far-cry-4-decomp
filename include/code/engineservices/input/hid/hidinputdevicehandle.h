// Which device, of which driver.
#pragma once
#include "fc4.h"

namespace HID {
class CInputDeviceHandle {
public:
    __forceinline CInputDeviceHandle() : m_driverIndex(~0u), m_inputDeviceId(~0u) {}
    __forceinline CInputDeviceHandle(uint32 driverIndex, uint32 deviceId)
        : m_driverIndex(driverIndex), m_inputDeviceId(deviceId) {}
    __forceinline CInputDeviceHandle(const CInputDeviceHandle& h)
        : m_driverIndex(h.m_driverIndex), m_inputDeviceId(h.m_inputDeviceId) {}
    CInputDeviceHandle& operator=(const CInputDeviceHandle&) = default;
    __forceinline bool IsValid() const { return m_inputDeviceId != ~0u; }  // our name
    __forceinline bool operator!=(const CInputDeviceHandle& h) const {
        return m_inputDeviceId != h.m_inputDeviceId || m_driverIndex != h.m_driverIndex;
    }

    uint32 m_driverIndex;
    uint32 m_inputDeviceId;
};
}  // namespace HID
