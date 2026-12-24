#pragma once
#include "code/core/containers/string.h"
#include "code/core/thread/critsection.h"
#include "code/platforms/windows/engineservices/input/hid/directinputdevice.h"
#include "external/gear/container/rbtree.h"

struct HINSTANCE__;

namespace HID {
// Keyboards, mice and the pads that XInput doesn't handle. A device's id is its index in m_devices plus 1.
class DirectInputDriver : public InputDriver {
public:
    DirectInputDriver(HINSTANCE__* instance);
    ~DirectInputDriver() override;
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void Update(float deltaTime, EventHandler* eventHandler) override;
    unsigned short GetDeviceCount() const override;
    void GetAllDeviceIds(ndVector<uint32>& deviceIds) const override;
    DeviceType GetDeviceType(uint32 deviceId) const override;
    DeviceSubType GetDeviceSubType(uint32 deviceId) const override;
    DeviceSpecificType GetDeviceSpecificType(uint32 deviceId) const override;
    const GUID& GetDeviceGUID(uint32 deviceId) const override;
    const GUID& GetDeviceProductGUID(uint32 deviceId) const override;
    const WCHAR* GetDeviceName(uint32 deviceId) const override;
    float GetDeviceIdleTime(uint32 deviceId) const override;
    uint64 GetDeviceUserProfileId(uint32) const override { return 0; }
    unsigned char GetInputCount(uint32 deviceId) override;
    InputType GetInputType(uint32 deviceId, unsigned char inputIndex) override;
    float GetInputValue(uint32 deviceId, unsigned char inputIndex) override;
    const WCHAR* GetInputName(uint32 deviceId, unsigned char inputIndex) override;
    long GetInputIndex(uint32 deviceId, SpecificInput specificInput) override;
    bool IsButtonDown(uint32 deviceId, unsigned char inputIndex, TestMode testMode, FrameIndex frame) override;
    bool IsSignalTriggered(uint32 deviceId, unsigned char inputIndex, TestMode testMode) const override;
    bool IsGameController(uint32 deviceId) const override;
    void ClearDeviceInput(uint32 deviceId) override;
    void SetDeadzone(float*, long) override {}
    void ScanDevices() override;
    void AcquireDevices(void* window) override;
    void AcquireMouse() override;
    void UnacquireDevices() override;
    void UnacquireMouse() override;
    bool IsMouseCaptured() const override;
    void SetMouseExclusive(bool exclusive, void* window) override;
    bool HasThereBeenAnyKeyInput() override;
    long GetLowLevelInputIndex(uint32 deviceId, unsigned char inputIndex) override;

private:
    void EnumerateDevices();
    static int EnumDevicesCallback(const DIDEVICEINSTANCEW* instance, void* driver);
    int EnumDevicesCallback(const DIDEVICEINSTANCEW* instance);
    DirectInputDevice* CreateJoystickDevice(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType);
    bool IsXInputDevice(const _GUID& productGuid);
    void ReleaseDevices();
    void OnDisconnectDevice();

    __forceinline DirectInputDevice* GetDevice(uint32 deviceId) const {
        unsigned short index = static_cast<unsigned short>(deviceId - 1);
        if (index < m_deviceCount) {
            DirectInputDevice* device = m_devices[index];
            if (device && device->IsConnected())
                return device;
        }
        return nullptr;
    }
    __forceinline float GetInputValue(uint32 deviceId, unsigned char inputIndex, FrameIndex frame) const {
        DirectInputDevice* device = GetDevice(deviceId);
        return device ? device->GetInputValue(inputIndex, frame) : 0.0f;
    }
    __forceinline unsigned short GetFoundDeviceCount() {
        m_lock.Lock();
        unsigned short count = m_foundDeviceCount;
        m_lock.Unlock();
        return count;
    }
    __forceinline void SetFoundDeviceCount(unsigned short count) {
        m_lock.Lock();
        m_foundDeviceCount = count;
        m_lock.Unlock();
    }

    enum { MAX_DEVICES = 256 };

    IDirectInput8W* m_directInput;
    DirectInputDevice* m_devices[MAX_DEVICES];
    HWND m_window;
    bool m_isMouseAcquired;
    unsigned short m_foundDeviceCount;  // under m_lock: what EnumerateDevices left in m_devices
    unsigned short m_deviceCount;
    unsigned short m_connectedDeviceCount;
    CCritSection m_lock;
    HANDLE m_scanEvent;   // signalled for the scan thread to enumerate. No code of the PC build starts one.
    HANDLE m_scanThread;
    unsigned short m_enumeratedDeviceCount;  // while enumerating
    bool m_isScanThreadStopping;
    ndSet<ndWString> m_devicePaths;  // of the pads seen by IsXInputDevice

public:
    int m_xInputDeviceCount;
    int m_orbisDeviceCount;
};
FC4_OFFSET(DirectInputDriver, m_xInputDeviceCount, 0x898);
FC4_SIZE(DirectInputDriver, 0x8A0);
}  // namespace HID
