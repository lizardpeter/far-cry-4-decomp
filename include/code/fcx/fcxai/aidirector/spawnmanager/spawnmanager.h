// CSpawnManager: which soldiers, animals and vehicles exist around the players. Only what is reconstructed.
#pragma once
#include "code/core/containers/vector.h"

class CBudgetManager {
public:
    bool IsOverBudget() const;
};

struct SSpawnGroup {
    unsigned char unk_00[0x28];
    int m_spawnType;
};

class CSpawnManager {
private:
    void UpdateAggressiveDespawning();

    static const int kSpawnTypes = 19;
    struct SSpawnType {
        bool m_blockedBy[kSpawnTypes];
        bool m_willDespawn[kSpawnTypes];  // to make room for this type
        float m_aggressiveFactor;         // shrinks while others need the room; 1 otherwise
        bool m_aggressiveIncrease;
        bool m_spawnImmediate;
        bool m_blockMissionStart;
    };

    friend struct CSpawnManagerLayout;
    unsigned char unk_000[0x28];
    SSpawnType m_spawnTypes[kSpawnTypes];
    unsigned char unk_3B8[0x130];
    ndVector<SSpawnGroup*> m_groups;
    unsigned char unk_4F8[0xB8];
    CBudgetManager* m_budgetManager;
};
struct CSpawnManagerLayout {
    FC4_OFFSET(CSpawnManager, m_groups, 0x4E8);
    FC4_OFFSET(CSpawnManager, m_budgetManager, 0x5B0);
};
