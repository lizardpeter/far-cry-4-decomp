// CStepEntityUpdater: one step (before or after physics) at one level of the hierarchy, with an updater for each class.
#pragma once
#include "code/core/containers/hashmap.h"
#include "code/crygame/entity/entitysystemupdater.h"

class CStepEntityUpdater {
    typedef ndHashMap<unsigned long, CEntitySystemUpdater*> UpdaterMap;  // by class ID; our name

public:
    ~CStepEntityUpdater();
    __forceinline void RegisterObject(CStringID type, void* object) {
        GetUpdater(type, true)->second->RegisterObject(object, false);
    }
    void UnregisterObject(CStringID type, void* object);
    void UpdateUpdater(CStringID type, UpdateMethod method);  // gives the class another Update function
    __forceinline void Schedule() { m_traverseAll->Schedule(); }

private:
    UpdaterMap::Iterator GetUpdater(CStringID type, bool create);

    UpdaterMap m_updaters;  // our names
    CEntityUpdateTraverseAll* m_traverseAll;
    EEntityUpdateStep m_step;
    uint32 m_level;
    CStepEntityUpdater* m_next;  // the same step a level further down
};
FC4_SIZE(CStepEntityUpdater, 0x38);
