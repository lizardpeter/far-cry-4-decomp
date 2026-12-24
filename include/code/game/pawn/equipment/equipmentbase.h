// code/game/pawn/equipment/equipmentbase.h (partial): what a pawn can hold, weapons and gadgets.
#pragma once
#include "code/engine/entity/entity.h"
#include "virtualcall.h"

class CPawn;

enum EBonusAttribute {
    EBonusAttribute_Accuracy = 0x01,
    EBonusAttribute_Degradation = 0x06,
    EBonusAttribute_HipAccuracy = 0x13,
    EBonusAttribute_BusyDuration = 0x6F,
    EBonusAttribute_BulletCount = 0x84,  // our name
    EBonusAttribute_FLAG_FullAuto = 0x89,
};

// (Its own file in the original.) A class that has bonuses, its own and those it is lent.
class CBonusPlanOwner {
public:
    bool HasBonusOfType(EBonusAttribute type) const;

    char unk_00[0x38];

protected:
    float GetBonus2(CBonusPlanOwner* other, EBonusAttribute type, float value, bool unk) const;
};

class CEquipmentBase : public CEntityComponent, public CBonusPlanOwner {
public:
    virtual float GetUseRate();

    void UpdateBusyTime();
    CPawn* GetWielder() const;
    CPawn* GetOwner() const;
    float GetBonusWithWielder(EBonusAttribute type, float value, bool unk) const;
    float GetBonusWithWielder(CPawn* wielder, EBonusAttribute type, float value, bool unk) const;

protected:
    virtual float GetBusyDuration();
    bool IsReadyToUse(float expectedTime);

public:
    void* m_useStrategy;
    char unk_58[0x18];
    TEntityHandle<CEntity> m_owner;
    TEntityHandle<CEntity> m_wielder;
    float m_busyUntilTime;
    uint32 m_animationValue;
    bool m_isSpawnedByScript;
    bool m_byPassLockHiresCustom;
};
FC4_OFFSET(CEquipmentBase, m_useStrategy, 0x50);
FC4_OFFSET(CEquipmentBase, m_wielder, 0x78);
FC4_OFFSET(CEquipmentBase, m_busyUntilTime, 0x80);
