// code/fcx/fcxai/aidirector/spawnmanager/spawnmanager.cpp (partial)
#include "code/fcx/fcxai/aidirector/spawnmanager/spawnmanager.h"

// 1815B9AA0  code/fcx/fcxai/aidirector/spawnmanager/spawnmanager.cpp:3831
void CSpawnManager::UpdateAggressiveDespawning() {
    if (m_budgetManager->IsOverBudget()) {
        for (SSpawnGroup **it = m_groups.Begin(), **end = m_groups.End(); it != end; ++it) {
            const SSpawnType& wanted = m_spawnTypes[(*it)->m_spawnType];
            for (int i = 0; i < kSpawnTypes; ++i)
                if (wanted.m_willDespawn[i])
                    m_spawnTypes[i].m_aggressiveIncrease = true;
        }
    }
    for (SSpawnType& type : m_spawnTypes) {
        if (type.m_aggressiveIncrease) {
            type.m_aggressiveIncrease = false;
            type.m_aggressiveFactor *= 0.96f;
        } else {
            type.m_aggressiveFactor = 1.0f;
        }
    }
}
