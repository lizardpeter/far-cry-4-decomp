// CEntityUpdateManager: updates entities and components each frame. The game's is CFcxEntityUpdateManager
// (code/crygame/entity/fcxentityupdatemanager.h).
#pragma once
#include "code/core/basic/singleton.h"
#include "code/engine/entity/component/entitycomponent.h"
#include "code/engineservices/job/jobscheduler.h"
#include "external/gear/container/rbtree.h"

// A class known only by its ID, and its Update function: called for an entity or a component without a vtable.
class UnknownType {};
typedef void (UnknownType::*UpdateMethod)(float deltaTime, EEntityUpdateFlags updateFlags);  // our name

class CEntityUpdateManager {
    FC4_SINGLETON(CEntityUpdateManager)
    virtual ~CEntityUpdateManager();

    // An entity, with its components or without. (MSVC lays overloads out in reverse: the component's come first.)
    virtual void RegisterForUpdate(CEntity* entity, bool components) = 0;
    virtual void RegisterForUpdate(CEntityComponent* component) = 0;
    virtual void UnregisterForUpdate(CEntity* entity, bool components) = 0;
    virtual void UnregisterForUpdate(CEntityComponent* component) = 0;
    virtual void RegisterNewTypeToUpdate(CStringID type, UpdateMethod method, bool updateExisting) = 0;
    virtual void UnregisterTypeToUpdate(CStringID type) = 0;

    __forceinline void Update(float deltaTime, EEntityUpdateStep step) { UpdatePrivate(deltaTime, step); }
    UpdateMethod GetUpdateMethod(unsigned long type);  // null for a type that has none
    __forceinline CJobListSync& GetSync() { return m_sync; }

protected:
    __forceinline CEntityUpdateManager() : m_sync(0) { ms_instance = this; }

private:
    virtual void UpdatePrivate(float deltaTime, EEntityUpdateStep step) = 0;

protected:
    ndMap<uint32, UpdateMethod> m_updateMethod;  // by class ID
    CJobListSync m_sync;                         // jobs the updates have started

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CEntityUpdateManager, m_updateMethod, 8);
        FC4_OFFSET(CEntityUpdateManager, m_sync, 0x38);
    }
};
FC4_SIZE(CEntityUpdateManager, 0x60);
