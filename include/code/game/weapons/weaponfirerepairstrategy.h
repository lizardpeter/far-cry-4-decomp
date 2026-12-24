// code/game/weapons/weaponfirerepairstrategy.h (partial): the repair tool. The members' names are ours.
#pragma once
#include "code/game/weapons/weaponfirebulletstrategy.h"

class CWeaponFireRepairStrategy : public CWeaponFireStrategy {
public:
    virtual void Update(float fDelta);

    char unk_68[0xD0 - 0x68];
    bool m_isReady;
    bool m_isInUse;
    float m_timeToNextRepair;
    char unk_D8[0x178 - 0xD8];
    float m_timeToNextStim;  // 0 while the tool isn't in use
    float m_stimInterval;
};
FC4_OFFSET(CWeaponFireRepairStrategy, m_isInUse, 0xD1);
FC4_OFFSET(CWeaponFireRepairStrategy, m_timeToNextRepair, 0xD4);
FC4_OFFSET(CWeaponFireRepairStrategy, m_timeToNextStim, 0x178);
FC4_OFFSET(CWeaponFireRepairStrategy, m_stimInterval, 0x17C);
