// HID::DirectInputDevice: one DirectInput 8 device. PC only and without a source path in the original: the path, the
// member names and the comments are ours.
#pragma once
#include "code/engineservices/input/hid/hidclientinterface.h"
#include "code/engineservices/input/hid/hidinputdriver.h"
#include "external/microsoft/dinput.h"

namespace HID {
class DirectInputDevice {
public:
    DirectInputDevice(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType);
    virtual ~DirectInputDevice();
    virtual bool Setup(IDirectInput8W* directInput) = 0;
    virtual void ResetState(bool resetIdleTime) = 0;
    virtual DeviceType GetType() const = 0;
    virtual DeviceSubType GetSubType() const;
    virtual DeviceSpecificType GetSpecificType() const = 0;
    // True while the device can be read. It is called every frame.
    virtual bool Acquire(HWND window, bool acquireMouse) = 0;
    // Without a window every device is given up; with one, only the mouse, unless `keepMouse`.
    virtual void Unacquire(HWND window, bool keepMouse);
    virtual bool IsIdle() const = 0;
    virtual float GetInputValue(unsigned char inputIndex, InputDriver::FrameIndex frame) = 0;
    virtual const WCHAR* _GetInputName(unsigned char inputIndex) = 0;
    virtual unsigned char GetInputCount() = 0;
    virtual InputType GetInputType(unsigned char inputIndex) = 0;
    virtual long GetInputIndex(SpecificInput specificInput) = 0;
    virtual long GetLowLevelInputIndex(unsigned char inputIndex) = 0;
    virtual float GetInputAnalogThreshold(unsigned char inputIndex) = 0;
    virtual bool IsMouseCaptured() const;
    virtual void SetMouseExclusive(bool, HWND) {}
    virtual bool HasThereBeenAnyKeyInput() = 0;

    bool Update(float deltaTime);
    void UpdateStatus(long result);
    const WCHAR* GetInstanceName() const;
    const WCHAR* GetInputName(unsigned char inputIndex);
    void PreCacheInputNames(uint64 count);

    static void* operator new(uint64 size) noexcept { return Client->Alloc(size, "DirectInputDevice::operator new", nullptr); }
    static void operator delete(void* address) { Client->Free(address); }

    // Our name: a frame without the device.
    __forceinline void UpdateIdle(float deltaTime) {
        m_currentFrame ^= 1;
        m_idleTime += deltaTime;
        UpdateDeviceIdleState(m_currentFrame);
    }

private:
    // Reads the device into the state of `frame`, 0 or 1.
    virtual long UpdateDeviceState(uint32 frame) = 0;
    // Clears the state of `frame`, for a device that isn't acquired.
    virtual void UpdateDeviceIdleState(uint32 frame) = 0;

protected:
    static HWND GetMasterWindow(HWND window);
    void FixDirectInputButtonIndex(WCHAR* out, uint64 size, const WCHAR* name, long number);
    __forceinline void ReleaseDevice() {
        m_device->Release();
        m_device = nullptr;
        m_isValid = false;
        m_isAcquired = false;
    }

    WCHAR* m_inputNames[256];

public:
    __forceinline bool IsConnected() const { return m_isValid && m_device; }

    GUID m_instanceGuid;
    GUID m_productGuid;
    IDirectInputDevice8W* m_device;
    uint32 m_currentFrame;  // which of the two states is the current one; the other is the previous frame's
    float m_idleTime;
    DeviceSubType m_subType;
    bool m_isValid;
    bool m_isConnectionNotified;
    bool m_isAcquired;
};
FC4_OFFSET(DirectInputDevice, m_instanceGuid, 0x808);
FC4_OFFSET(DirectInputDevice, m_device, 0x828);
FC4_OFFSET(DirectInputDevice, m_isAcquired, 0x83E);
FC4_SIZE(DirectInputDevice, 0x840);

// Copies as much as fits, always terminated.
__forceinline void CopyString(WCHAR* to, uint64 size, const WCHAR* from) {
    if (!to || !size)
        return;
    for (uint64 n = 1; *from && n < size; ++n)
        *to++ = *from++;
    *to = 0;
}
}  // namespace HID
