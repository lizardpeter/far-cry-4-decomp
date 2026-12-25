// P0132: a guest who has loaded the world before the host is ready for it isn't left waiting for ever.
//
// Loading together is a row of states ("PreLoadWorld", "LoadWorld", ...). Each player's operations finish them, and the
// host waits until all have finished one. CNetGameCtrlOnLoadWorldSync finishes "LoadWorld" once, as it starts, and only if
// the host has put the player into that state by then. A guest whose world was there first, while the host was still
// restarting its own ("RestartWorld"), got the state a moment later and never finished it; both looked at the loading
// picture until the host threw the guest out. So this tries again each frame, as the original's own operation for the
// state before does (CNetGameCtrlPreLoadWorldSyncStart::DoUpdate, 1809750B0). Unloading is built the same way.
#include "code/core/strings/stringid.h"
#include "code/core/containers/vector.h"

class CSessionManager {
public:
    static CSessionManager* GetInstance() { return ms_instance; }
    bool IsHostingCurrentSession() const;

protected:
    FC4_EXTERN_MEMBER CSessionManager* ms_instance;
};

struct CNetGameCtrlState {
    void* vtable;
    bool m_isResolved;
    bool m_isActive;
};

class CNetGameCtrlStateMachine {
public:
    CNetGameCtrlState* Find(const CStringID& id) const { return CallGetState(this, id); }

    void* unk_0[2];
    CNetGameCtrlState** m_states;
    unsigned int m_stateCount;

private:
    static CNetGameCtrlState* CallGetState(const CNetGameCtrlStateMachine* self, const CStringID& id)
        __asm__("?GetState@CNetGameCtrlStateMachine@@AEAAPEAVCNetGameCtrlState@@AEBVCStringID@@@Z");
};

class CNetGameControllerManager {
public:
    static CNetGameControllerManager* GetInstance() { return ms_instance; }
    bool IsPeersStateSynched(const CStringID& state, bool orActive, bool onlyListed, ndVector<unsigned long>& missing);
    void KickPeer(unsigned long peer, const CStringID& reason);
    void OnLoadWorld();
    void OnUnloadWorld();

    char unk_0[0x68];
    CNetGameCtrlStateMachine* m_machine;

protected:
    FC4_EXTERN_MEMBER CNetGameControllerManager* ms_instance;
};

class CDynamicType;
const CStringID& GetObjectTypeId(const CNetGameCtrlState* state)
    __asm__("?GetObjectTypeId@CDynamicType@@QEBAAEBVCStringID@@XZ");
extern "C" bool HasTimedOut(const void* operation) __asm__("?HasTimedOut@CGameOperation@@IEBA_NXZ");
extern "C" __declspec(dllimport) const char g_onLoadWorldSyncVtable[]
    __asm__("??_7CNetGameCtrlOnLoadWorldSync@@6BCDynamicType@@@");
extern "C" __declspec(dllimport) const char g_onUnloadWorldSyncVtable[]
    __asm__("??_7CNetGameCtrlOnUnloadWorldSync@@6BCDynamicType@@@");

class CNetGameCtrlStateBaseSynchOp {
protected:
    virtual void DoUpdate(float deltaTime);

private:
    char unk_8[0x40];
    CStringID m_state;
    bool m_isHost;
    bool m_orActive;
    bool m_onlyListed;

    void** Vtable() const { return *(void** const*)this; }
    void Done() { ((void (*)(void*, int))Vtable()[12])(this, 2 /* succeeded */); }
    const CStringID& KickReason(CStringID& room, unsigned long peer) const {
        return *((const CStringID* (*)(const void*, CStringID*, unsigned long))Vtable()[15])(this, &room, peer);
    }
};

// 180967780  netgamecontrolleroperations.cpp:166
void CNetGameCtrlStateBaseSynchOp::DoUpdate(float) {
    CNetGameControllerManager* manager = CNetGameControllerManager::GetInstance();
    m_isHost = CSessionManager::GetInstance()->IsHostingCurrentSession();
    CNetGameCtrlStateMachine* machine = manager->m_machine;
    CNetGameCtrlState* state = machine ? machine->Find(m_state) : nullptr;

    if (state && state->m_isActive && !state->m_isResolved) {  // it came after DoExecute
        if ((const char*)Vtable() == g_onLoadWorldSyncVtable)
            manager->OnLoadWorld();
        else if ((const char*)Vtable() == g_onUnloadWorldSyncVtable)
            manager->OnUnloadWorld();
    }

    bool isThere = state && state->m_isResolved;
    if (!isThere && m_orActive && machine)
        for (unsigned int i = 0; i < machine->m_stateCount; ++i)
            if (machine->m_states[i]->m_isActive) {
                isThere = GetObjectTypeId(machine->m_states[i]) == m_state;
                break;
            }
    if (!isThere)
        return;
    if (!m_isHost)
        return Done();
    ndVector<unsigned long> missing;
    if (manager->IsPeersStateSynched(m_state, m_orActive, m_onlyListed, missing))
        return Done();
    if (HasTimedOut(this))
        for (unsigned int i = 0; i < missing.Size(); ++i) {
            CStringID room;
            manager->KickPeer(missing[i], KickReason(room, missing[i]));
        }
}
