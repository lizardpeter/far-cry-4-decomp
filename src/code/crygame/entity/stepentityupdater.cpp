#include "code/crygame/entity/stepentityupdater.h"
#include "code/engineservices/nomadobject/dynamictype.h"

// 180EF8BA0  code/crygame/entity/stepentityupdater.cpp:74
void CStepEntityUpdater::UnregisterObject(CStringID type, void* object) {
    UpdaterMap::Iterator found = m_updaters.Find(type.GetUniqueID());
    if (found)
        found->second->UnregisterObject(object, false);
}

// 180EF7350  code/crygame/entity/stepentityupdater.cpp:114
void CStepEntityUpdater::UpdateUpdater(CStringID type, UpdateMethod method) {
    UpdaterMap::Iterator found = m_updaters.Find(type.GetUniqueID());
    if (found) {
        if (CEntityUpdaterPass* pass = DynamicCast<CEntityUpdaterPass, 1>(found->second->GetFirstPass()))
            pass->m_method = method;
    }
}
