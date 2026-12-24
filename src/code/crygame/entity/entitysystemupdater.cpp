// Not here yet: the constructor with its table of priorities (s_InjectUpdaterConfiguration), the destructor and
// OnCompletion.
#include "code/crygame/entity/entitysystemupdater.h"
#include <intrin.h>
#include "code/crygame/entity/fcxentityupdatemanager.h"

// 180EEEFC0  code/crygame/entity/entitysystemupdater.cpp:12
void CEntityUpdaterPass::Update() { m_updater->Update(m_method); }

__forceinline int CEntitySystemUpdater::FindIndex(void* object) const {
    int low = 0;
    for (int high = (int)m_objects.Size(); low < high;) {
        const int middle = (low + high) / 2;
        if (m_objects[middle] < object)
            low = middle + 1;
        else
            high = middle;
    }
    return low < (int)m_objects.Size() && m_objects[low] == object ? low : ~low;
}

__forceinline void CEntitySystemUpdater::RegisterForCompletion() {
    if (_InterlockedCompareExchange(&m_isWaitingForCompletion, 1, 0) == 0)
        CFcxEntityUpdateManager::GetInstance()->RegisterForCompletionNotification(this);
}

// 180EF2C30  code/crygame/entity/entitysystemupdater.cpp:55
bool CEntitySystemUpdater::RegisterObject(void* object, bool now) {
    if (!now && CFcxEntityUpdateManager::GetInstance()->IsUpdating()) {
        m_postponed.Add((void*)((uint64)object | 1));
        RegisterForCompletion();
        return true;
    }
    const int index = FindIndex(object);
    if (index < 0)
        m_objects.Insert(m_objects.Begin() + ~index, object);
    m_traverseAll->OnObjectRegistered(this);
    return index < 0;
}

// 180EF2DB0  code/crygame/entity/entitysystemupdater.cpp:79
bool CEntitySystemUpdater::UnregisterObject(void* object, bool now) {
    if (!now && CFcxEntityUpdateManager::GetInstance()->IsUpdating()) {
        m_postponed.Add(object);
        RegisterForCompletion();
        return true;
    }
    const int index = FindIndex(object);
    if (index < 0)
        return false;
    m_traverseAll->OnObjectUnregistered(this);
    m_objects.LessItemsNative(m_objects.Begin() + index, 1);
    return true;
}

// 180EEB950  code/crygame/entity/entitysystemupdater.cpp:107
void CEntitySystemUpdater::Update(UpdateMethod method) {
    const EEntityUpdateFlags step = (EEntityUpdateFlags)(1 << m_step);
    const float deltaTime = ms_deltaTime;
    for (uint32 i = 0, count = m_objects.Size(); i < count; i++)
        (static_cast<UnknownType*>(m_objects[i])->*method)(deltaTime, step);
}

// 180EF2F10  code/crygame/entity/entitysystemupdater.cpp:190
void CEntitySystemUpdater::AddUpdatePass(CEntityUpdaterPassBase* pass) {
    m_passes.InlinePushBack(pass);
    m_traverseAll->RegisterUpdatePass(pass);
}
