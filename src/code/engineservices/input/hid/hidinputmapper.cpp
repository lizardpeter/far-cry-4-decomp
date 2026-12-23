// code/engineservices/input/hid/hidinputmapper.cpp (partial). Not here yet: construction, Update, locks and the
// definition of controls.
#include "code/engineservices/input/hid/hidinputmapper.h"

namespace HID {
// 180096B00  hidinputmapper.cpp:74
InputMapper* InputMapper::GetInstance() { return m_Instance; }

// 180096C50  hidinputmapper.cpp:351
bool InputMapper::DevicesAvailableTo(ClientType client) const { return IsAvailable(client); }

// 18009DF50  hidinputmapper.cpp:413
Controls::AbstractInput* InputMapper::GetControl(uint32 handle) const {
    ControlWrapper* control = GetWrapper(handle);
    return control ? control->GetControl() : nullptr;
}

// 18009DF70  hidinputmapper.cpp:539
float InputMapper::GetControlIdleTime(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    return control ? control->GetControlIdleTime() : -1.0f;
}

// 1800A2480  hidinputmapper.cpp:556
float InputMapper::GetControlValue(ClientType client, uint32 handle) {
    return IsAvailable(client) ? GetControlValue(handle) : 0.0f;
}

// 18009DFE0  hidinputmapper.cpp:566
float InputMapper::GetControlValue(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    return control ? control->GetControlValue() : 0.0f;
}

// 1800A24C0  hidinputmapper.cpp:583
bool InputMapper::IsControlDown(ClientType client, uint32 handle) {
    if (!IsAvailable(client) || !(GetControlTimeSinceLastPressed(handle) >= 0.0))
        return false;
    return IsControlDown(handle);
}

// 18009E050  hidinputmapper.cpp:600
bool InputMapper::IsControlDown(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    return control && control->IsControlDown();
}

// 18009E0C0  hidinputmapper.cpp:639
double InputMapper::GetControlTimeSinceLastPressed(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    if (!control)
        return -1.0;
    control->IsControlPressed();
    return control->GetControlTimeSinceLastPressed();
}

// 1800A2540  hidinputmapper.cpp:658
bool InputMapper::IsControlPressed(ClientType client, uint32 handle) {
    return IsAvailable(client) && IsControlPressed(handle);
}

// 18009E140  hidinputmapper.cpp:668
bool InputMapper::IsControlPressed(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    return control && control->IsControlPressed();
}

// 1800A2580  hidinputmapper.cpp:686  A release counts only for the client that could see the press: one pressed since the
// devices were released to it, or before they were locked away.
bool InputMapper::IsControlReleased(ClientType client, uint32 handle) {
    if (!IsAvailable(client))
        return false;
    double sincePressed = GetControlTimeSinceLastPressed(handle);
    if (!(sincePressed >= 0.0))
        return false;
    if (sincePressed < m_Time - m_UnlockTime[client] || sincePressed > m_Time - m_lockTime[client])
        return IsControlReleased(handle);
    return false;
}

// 18009E1B0  hidinputmapper.cpp:703
bool InputMapper::IsControlReleased(uint32 handle) {
    ControlWrapper* control = GetWrapper(handle);
    return control && control->IsControlReleased();
}

// 1800A2640  hidinputmapper.cpp:721  Locks don't matter here.
bool InputMapper::IsSignalTriggered(ClientType, uint32 handle) const {
    ControlWrapper* control = GetWrapper(handle);
    return control && control->IsSignalTriggered();
}

// 18009E300  hidinputmapper.cpp:882
long InputMapper::GetLockCount(ClientType client) const {
    return static_cast<uint32>(client) < CLIENT_TYPE_COUNT ? static_cast<long>(m_LockOwners[client].Size()) : 0;
}

// 180096C80  hidinputmapper.cpp:896
const ndVector<InputMapper::SLockInfo>& InputMapper::GetClientTypeLockOwnersList(ClientType client) const {
    const ndVector<int>& owners = m_LockOwners[static_cast<uint32>(client) < CLIENT_TYPE_COUNT ? client : 0];
    return reinterpret_cast<const ndVector<SLockInfo>&>(owners);
}

// 180096CA0  hidinputmapper.cpp:920
void InputMapper::ClearInput() {
    for (uint32 client = 0; client < CLIENT_TYPE_COUNT; ++client)
        SetUnlockTime(client);
    GetKeyboardCharacters();
}

// 180096BB0
void InputMapper::UpdateLockTime(ClientType client) {
    for (uint64 i = static_cast<uint64>(client + 1); i < CLIENT_TYPE_COUNT; ++i)
        m_lockTime[i] = m_Time;
}

// 180096B10
void InputMapper::UpdateUnlockTime(ClientType client) { SetUnlockTime(static_cast<uint32>(client)); }
}  // namespace HID
