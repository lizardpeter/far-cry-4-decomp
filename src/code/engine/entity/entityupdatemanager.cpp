#include "code/engine/entity/entityupdatemanager.h"

// 180707C00  code/engine/entity/entityupdatemanager.cpp:19
UpdateMethod CEntityUpdateManager::GetUpdateMethod(unsigned long type) {
    auto found = m_updateMethod.Find(type);
    return found != m_updateMethod.End() ? found->second : nullptr;
}
