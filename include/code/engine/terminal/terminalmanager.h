// code/engine/terminal/terminalmanager.h (partial)
#pragma once
#include "code/engine/entity/entity.h"
#include "virtualcall.h"

class CCameraComponent;
class ITerminalInputListener;

// A player's screen and controls. (Its own file in the original.)
class ITerminal {
public:
    virtual void unk_00();
    virtual void unk_08();
    virtual void AddInputListener(ITerminalInputListener* listener, const char* name);
};
class CTerminalCameraMonitor {
public:
    CCameraComponent* GetCamera();
};
class CTerminal {
public:
    __forceinline CTerminalCameraMonitor* GetCameraMonitor() { return CallVirtual<CTerminalCameraMonitor*>(this, 0x28); }  // our name
    void SetCamera(TEntityHandle<CEntity> camera, bool unk);
};

class CTerminalManager {
public:
    static __forceinline CTerminalManager* GetInstance() { return ms_instance; }
    __forceinline unsigned int GetTerminalCount() const { return m_terminalCount; }
    __forceinline ITerminal* GetFirstTerminal() const { return m_terminalCount ? *m_terminals : nullptr; }  // our name
    CTerminal* GetTerminalFocusedOnEntity(EntityId id);
    bool IsFocusedOn(const TEntityHandle<CEntity>& entity);
    CTerminal* GetTerminal(unsigned int index);
    bool OnCameraUnloaded(CCameraComponent* camera);
    bool RemoveInputListener(ITerminalInputListener* listener);

protected:
    char unk_00[8];
    ITerminal** m_terminals;
    unsigned int m_terminalCount;  // of a vector of CTerminal*

    FC4_EXTERN_MEMBER CTerminalManager* ms_instance;
};
