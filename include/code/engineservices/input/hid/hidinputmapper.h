// HID::InputMapper: named controls over the devices' inputs, and who may read them (partial).
#pragma once
#include "code/engineservices/input/hid/hidinputcontrolwrapper.h"

class CStringID;

namespace HID {
struct IInputUpdateNotification {
    virtual void OnInputUpdate() = 0;  // our name
};

class InputMapper : public InputManager {
public:
    struct SLockInfo;

    static InputMapper* GetInstance();
    void ClearInput() override;

    // Clients are ranked: the lowest type that holds a lock keeps the devices from every type above it.
    bool DevicesAvailableTo(ClientType client) const;
    Controls::AbstractInput* GetControl(uint32 handle) const;
    float GetControlIdleTime(uint32 handle);
    float GetControlValue(ClientType client, uint32 handle);
    bool IsControlDown(ClientType client, uint32 handle);
    bool IsControlPressed(ClientType client, uint32 handle);
    bool IsControlReleased(ClientType client, uint32 handle);
    bool IsSignalTriggered(ClientType client, uint32 handle) const;
    CInputDeviceHandle GetDeviceHandleFromInputHandle(uint32 handle) const;
    long GetLockCount(ClientType client) const;
    const ndVector<SLockInfo>& GetClientTypeLockOwnersList(ClientType client) const;

private:
    float GetControlValue(uint32 handle);
    bool IsControlDown(uint32 handle);
    double GetControlTimeSinceLastPressed(uint32 handle);
    bool IsControlPressed(uint32 handle);
    bool IsControlReleased(uint32 handle);
    void UpdateLockTime(ClientType client);
    void UpdateUnlockTime(ClientType client);
    const WCHAR* GetKeyboardCharacters() override;

    __forceinline ControlWrapper* GetWrapper(uint32 handle) const {  // our name
        return handle < m_inputControlsList.Size() ? m_inputControlsList[handle] : nullptr;
    }
    __forceinline bool IsAvailable(ClientType client) const {  // DevicesAvailableTo, inlined in this file
        if (static_cast<uint32>(client) >= CLIENT_TYPE_COUNT)
            return false;
        uint32 lowestLock = m_LockState & (0u - m_LockState);
        return !m_LockState || (1u << client) <= lowestLock;
    }
    __forceinline void SetUnlockTime(uint32 client) {  // UpdateUnlockTime, inlined in ClearInput
        for (uint64 i = client + 1; i < CLIENT_TYPE_COUNT; ++i)
            m_UnlockTime[i] = m_Time;
    }

    FC4_EXTERN_MEMBER InputMapper* m_Instance;

    char unk_120[8];  // of the manager
    ndVector<ControlWrapper*> m_inputControlsList;  // a control's handle is its index
    double m_Time;
    double m_lockTime[CLIENT_TYPE_COUNT];    // when a client before this one last locked
    double m_UnlockTime[CLIENT_TYPE_COUNT];  // and released
    ndVector<int> m_LockOwners[CLIENT_TYPE_COUNT];  // of SLockInfo
    uint32 m_LockState;                      // a bit for each client type with an owner
    ndVector<int> m_gamepadConnectedEventCBList;  // of callbacks
    ndVector<int> m_gamepadDisconnectedEventCBList;
    char unk_288[0x30];  // a CCritSection
    IInputUpdateNotification* m_inputUpdateNotifier;  // while set, it is called instead of updating the controls
};
FC4_SIZE(InputMapper, 0x2C0);
}  // namespace HID
