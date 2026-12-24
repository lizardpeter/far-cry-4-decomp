// Not here yet: the constructor and destructor, and the ends of a step (WaitUntilDone, OnCompletion), which belong to the
// job system's fibers and lock-free lists.
#include "code/crygame/entity/fcxentityupdatemanager.h"
#include "code/engine/entity/entity.h"

// The class whose updater takes the object: for some, a class it derives from.
const CDynamicType::SHierarchyInfo* s_GetHierarchyInfoToUse(CDynamicType* object);

static __forceinline CStringID GetTypeToUse(CDynamicType* object) {  // our name
    const CDynamicType::SHierarchyInfo* info = s_GetHierarchyInfoToUse(object);
    return info->m_hierarchy[info->m_hierarchyLevel - 1];
}

// 180EF8A10  code/crygame/entity/fcxentityupdatemanager.cpp:119
void CFcxEntityUpdateManager::RegisterNewTypeToUpdate(CStringID type, UpdateMethod method, bool updateExisting) {
    m_updateMethod[type.GetUniqueID()] = method;
    if (updateExisting) {
        for (uint32 i = 0; i < m_levels.Size(); i++) {
            for (CStepEntityUpdater& step : m_levels[i]->m_steps)
                step.UpdateUpdater(type, method);
        }
    }
}

// 180EF8AC0  code/crygame/entity/fcxentityupdatemanager.cpp:139
void CFcxEntityUpdateManager::UnregisterTypeToUpdate(CStringID type) {
    auto found = m_updateMethod.Find(type.GetUniqueID());
    if (found != m_updateMethod.End()) {
        m_updateMethod.Erase(found);
        for (uint32 i = 0; i < m_levels.Size(); i++)
            m_levels[i]->EraseUpdater(type);
    }
}

// 180EF9230  code/crygame/entity/fcxentityupdatemanager.cpp:156
void CFcxEntityUpdateManager::RegisterForUpdate(CEntity* entity, bool components) {
    if (!entity->IsOkToUpdate())
        return;
    entity->OnRegisterForUpdate();
    CEntityUpdateHierarchyLevel* level = GetOrCreatePass(entity->GetHierarchyLevel());
    for (uint32 step = 0; EEntityUpdateFlags_All & ~((1 << step) - 1); step++) {
        if (entity->GetUpdateFlags() & 1 << step)
            level->m_steps[step].RegisterObject(GetTypeToUse(entity), entity);
        if (components) {
            for (uint32 i = 0, count = entity->GetComponentCount(); i < count; i++) {
                CEntityComponent* component = entity->m_components[i];
                if (component && component->GetUpdateFlags() & 1 << step)
                    level->m_steps[step].RegisterObject(GetTypeToUse(component), component);
            }
        }
    }
}

// 180EF93D0  code/crygame/entity/fcxentityupdatemanager.cpp:203
void CFcxEntityUpdateManager::UnregisterForUpdate(CEntity* entity, bool components) {
    const uint32 hierarchyLevel = entity->GetHierarchyLevel();
    if (hierarchyLevel >= m_levels.Size())
        return;
    CEntityUpdateHierarchyLevel* level = m_levels[hierarchyLevel];
    for (uint32 step = 0; EEntityUpdateFlags_All & ~((1 << step) - 1); step++) {
        if (entity->GetUpdateFlags() & 1 << step)
            level->m_steps[step].UnregisterObject(GetTypeToUse(entity), entity);
        if (components) {
            for (uint32 i = 0, count = entity->GetComponentCount(); i < count; i++) {
                CEntityComponent* component = entity->m_components[i];
                if (component && component->GetUpdateFlags() & 1 << step)
                    level->m_steps[step].UnregisterObject(GetTypeToUse(component), component);
            }
        }
    }
}

// 180EF9510  code/crygame/entity/fcxentityupdatemanager.cpp:256
void CFcxEntityUpdateManager::RegisterForUpdate(CEntityComponent* component) {
    CEntity* entity = component->GetEntity().GetPtr();
    if (!entity || !entity->IsOkToUpdate())
        return;
    CEntityUpdateHierarchyLevel* level = GetOrCreatePass(entity->GetHierarchyLevel());
    const uint32 flags = component->GetUpdateFlags();
    for (uint32 step = 0; flags & ~((1 << step) - 1); step++) {
        if (flags & 1 << step)
            level->m_steps[step].RegisterObject(GetTypeToUse(component), component);
    }
}

// 180EF95F0  code/crygame/entity/fcxentityupdatemanager.cpp:287
void CFcxEntityUpdateManager::UnregisterForUpdate(CEntityComponent* component) {
    const uint32 hierarchyLevel = component->GetEntity().GetPtr()->GetHierarchyLevel();
    if (hierarchyLevel >= m_levels.Size())
        return;
    CEntityUpdateHierarchyLevel* level = m_levels[hierarchyLevel];
    const uint32 flags = component->GetUpdateFlags();
    for (uint32 step = 0; flags & ~((1 << step) - 1); step++) {
        if (flags & 1 << step)
            level->m_steps[step].UnregisterObject(GetTypeToUse(component), component);
    }
}

// 180EF7190  code/crygame/entity/fcxentityupdatemanager.cpp:323
void CFcxEntityUpdateManager::UpdatePrivate(float deltaTime, EEntityUpdateStep step) {
    CEntitySystemUpdater::SetDeltaTime(deltaTime);
    m_done.Reset();
    if (m_levels.Size() == 0) {
        OnCompletion(step);
        return;
    }
    m_levels[0]->m_steps[step].Schedule();  // each level starts the next when it is done
    WaitUntilDone();
}
