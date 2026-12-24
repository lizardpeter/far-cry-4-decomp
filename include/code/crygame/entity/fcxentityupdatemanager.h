// CFcxEntityUpdateManager: the game's CEntityUpdateManager. It updates parents before their children, level by level.
#pragma once
#include "code/crygame/entity/stepentityupdater.h"
#include "external/gear/thread/event.h"

struct CEntityUpdateHierarchyLevel {
    CEntityUpdateHierarchyLevel(CEntityUpdateHierarchyLevel* previous, unsigned long level);
    void EraseUpdater(CStringID type);

    CStepEntityUpdater m_steps[2];  // by EEntityUpdateStep; our name
};
FC4_SIZE(CEntityUpdateHierarchyLevel, 0x70);

class CFcxEntityUpdateManager : public CEntityUpdateManager {
public:
    CFcxEntityUpdateManager();
    ~CFcxEntityUpdateManager() override;

    void RegisterForUpdate(CEntity* entity, bool components) override;
    void RegisterForUpdate(CEntityComponent* component) override;
    void UnregisterForUpdate(CEntity* entity, bool components) override;
    void UnregisterForUpdate(CEntityComponent* component) override;
    void RegisterNewTypeToUpdate(CStringID type, UpdateMethod method, bool updateExisting) override;
    void UnregisterTypeToUpdate(CStringID type) override;

    static __forceinline CFcxEntityUpdateManager* GetInstance() { return static_cast<CFcxEntityUpdateManager*>(ms_instance); }
    __forceinline bool IsUpdating() { return !m_done.TryWait(); }  // our name
    void WaitUntilDone();
    void RegisterForCompletionNotification(CEntitySystemUpdater* updater);

private:
    void UpdatePrivate(float deltaTime, EEntityUpdateStep step) override;
    CEntityUpdateHierarchyLevel* GetOrCreatePass(unsigned long level);
    void OnCompletion(EEntityUpdateStep step);

    ndVector<CEntityUpdateHierarchyLevel*> m_levels;  // our names
    Gear::Event m_done;                               // not set while a step is being updated
    ndVectorMap<void*, bool> m_postponed;             // CEntitySystemUpdater::OnCompletion's
    alignas(16) void* m_toNotify[4];                  // lock-free stack of the updaters with something put off

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CFcxEntityUpdateManager, m_levels, 0x60);
        FC4_OFFSET(CFcxEntityUpdateManager, m_done, 0x70);
        FC4_OFFSET(CFcxEntityUpdateManager, m_toNotify, 0x90);
    }
};
FC4_SIZE(CFcxEntityUpdateManager, 0xB0);
