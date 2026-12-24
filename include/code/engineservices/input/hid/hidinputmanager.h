// HID::InputManager: the input drivers and what they report this frame (partial).
#pragma once
#include "code/engineservices/input/hid/hidclientinterface.h"
#include "code/engineservices/input/hid/hidinputdriver.h"

namespace Gear {
class GearDefaultContainerInterface;
template <int N> class TagMarker;

// The first members of a BaseSacVector (partial).
template <class T, class Interface, class Tag, int N> class BaseSacVector {
public:
    void PushBack(const T& item);

    char unk_0[0x18];
    uint64 m_count;
    T* m_data;
    char unk_28[8];
};
}  // namespace Gear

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

struct DeviceEvent {
    CInputDeviceHandle m_DeviceHandle;
};

template <class T>
class Array : public Gear::BaseSacVector<T, Gear::GearDefaultContainerInterface, Gear::TagMarker<0>, 0> {};
FC4_SIZE(Array<DeviceEvent>, 0x30);

class InputManager : public EventHandler {
public:
    static InputManager* GetInstance();
    virtual void Update(float deltaTime);
    virtual const WCHAR* GetKeyboardCharacters();
    virtual void ClearInput();

    DeviceType GetDeviceType(CInputDeviceHandle handle) const;
    DeviceSubType GetDeviceSubType(CInputDeviceHandle handle) const;
    DeviceSpecificType GetDeviceSpecificType(CInputDeviceHandle handle) const;
    float GetDeviceIdleTime() const;
    bool IsButtonDown(CInputDeviceHandle handle, unsigned char inputIndex, InputDriver::TestMode testMode);
    bool IsButtonPressed(CInputDeviceHandle handle, unsigned char inputIndex, InputDriver::TestMode testMode);
    bool IsButtonReleased(CInputDeviceHandle handle, unsigned char inputIndex, InputDriver::TestMode testMode);
    void SetDeadzone(float* deadzones, long count, CInputDeviceHandle handle);
    void StopRumble(CInputDeviceHandle handle, unsigned char channel, float fadeOut);
    void AddKeyboardCharacter(WCHAR character);
    void AcquireDevices(void* window);
    bool AcquireMouse();
    bool UnacquireMouse();
    bool HasThereBeenAnyKeyInput();
    void UpdateLastUsedDeviceHandle(CInputDeviceHandle handle);
    const CInputDeviceHandle& GetLastUsedDeviceHandle() const;

    // Inlined everywhere in the PC build. Null for a handle of no driver.
    __forceinline InputDriver* GetInputDriver(const CInputDeviceHandle& handle) const {
        return handle.m_driverIndex < m_inputDriversList.Size() ? m_inputDriversList[handle.m_driverIndex] : nullptr;
    }
    // Expanded in place too: the driver's answer for one input, or the last argument.
    __forceinline InputType GetInputType(const CInputDeviceHandle& handle, unsigned char inputIndex) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetInputType(handle.m_inputDeviceId, inputIndex) : INPUT_TYPE_INVALID;
    }
    __forceinline long GetLowLevelInputIndex(const CInputDeviceHandle& handle, unsigned char inputIndex) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetLowLevelInputIndex(handle.m_inputDeviceId, inputIndex) : 0;
    }
    __forceinline const WCHAR* GetInputName(const CInputDeviceHandle& handle, unsigned char inputIndex) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetInputName(handle.m_inputDeviceId, inputIndex) : FC4_WIDE("");
    }
    __forceinline long GetInputIndex(const CInputDeviceHandle& handle, SpecificInput specificInput) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetInputIndex(handle.m_inputDeviceId, specificInput) : -1;
    }
    __forceinline float GetInputValue(const CInputDeviceHandle& handle, unsigned char inputIndex) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetInputValue(handle.m_inputDeviceId, inputIndex) : 0.0f;
    }
    __forceinline const WCHAR* GetDeviceName(const CInputDeviceHandle& handle) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetDeviceName(handle.m_inputDeviceId) : FC4_WIDE("");
    }
    __forceinline const GUID& GetDeviceGUID(const CInputDeviceHandle& handle) const {
        InputDriver* driver = GetInputDriver(handle);
        return driver ? driver->GetDeviceGUID(handle.m_inputDeviceId) : GUID::Null;
    }
    __forceinline static InputManager* Get() { return ms_instance; }  // GetInstance, expanded in place
    // Over the drivers. Ours.
    __forceinline InputDriver** begin() { return m_inputDriversList.Begin(); }
    __forceinline InputDriver** end() { return m_inputDriversList.End(); }
    __forceinline bool HasFocus() const { return m_HasFocus; }
    __forceinline static bool IsReloadingHIDFileNeeded() { return s_IsReloadingHIDFileNeeded; }  // both our names
    __forceinline static void ClearReloadingHIDFileNeeded() { s_IsReloadingHIDFileNeeded = false; }

protected:
    void DeviceDisconnectedNotification(uint32 deviceId, InputDriver* driver) override;
    void DeviceConnectedNotification(uint32 deviceId, InputDriver* driver) override;

    FC4_EXTERN_MEMBER InputManager* ms_instance;
    FC4_EXTERN_MEMBER bool s_IsReloadingHIDFileNeeded;  // the set of devices changed
    friend class DirectInputJoystick;
    friend class DirectInputDriver;

public:
    enum { KEYBOARD_CHARACTERS_MAX_COUNT = 64 };

    Array<DeviceEvent> m_DisconnectedEventList;
    Array<DeviceEvent> m_ConnectedEventList;
    ndVector<InputDriver*> m_inputDriversList;
    uint64 m_KeyboardCharacterCount;
    WCHAR m_KeyboardCharacter[KEYBOARD_CHARACTERS_MAX_COUNT];
    double m_AbsoluteTime;
    float m_BackupIdleTime;
    int m_MouseAcquireCount;
    int m_RumblePauseCount;
    unsigned short m_CurrentDriverIndex;
    bool m_FocusCaptured;
    bool m_HasFocus;
    CInputDeviceHandle m_lastUsedDeviceHandle;  // our name
};
FC4_SIZE(InputManager, 0x120);
FC4_OFFSET(InputManager, m_inputDriversList, 0x68);
FC4_OFFSET(InputManager, m_AbsoluteTime, 0x100);
FC4_OFFSET(InputManager, m_MouseAcquireCount, 0x10C);
FC4_OFFSET(InputManager, m_HasFocus, 0x117);
}  // namespace HID
