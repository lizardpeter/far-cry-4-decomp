// code/game/weapons/weaponfirebulletstrategy.h (partial), and what it needs of its bases and properties
#pragma once
#include "code/core/basic/random.h"
#include "code/core/containers/vector.h"
#include "code/game/pawn/beautifiers/spreadfactorstabiliser.h"
#include "code/game/weapons/weapon.h"

class CWeaponFireBulletProperties {
public:
    __forceinline const CSpreadData& GetSpread(bool isCrouched) const { return isCrouched ? m_bulletSpreadCrouch : m_bulletSpread; }  // our name

    char unk_00[0x378];
    bool m_useQuadrants;
    int m_bulletsPerShot;
    int m_burstLength;
    bool m_firesInBursts;
    char unk_385[3];
    float m_scatterPitch, m_scatterYaw;                  // degrees, across: a random turn of a shot of pellets, our names
    float m_quadrantSpreadPitch, m_quadrantSpreadYaw;    // and of each pellet
    float m_spreadPower;  // over 1, more shots go near the middle
    float m_shootingSpreadContractionSpeed;  // degrees a second, as the next
    float m_shootingSpreadExpansionSpeed;
    float m_jumpingStabilizationTime;
    float m_movementStabilizationTime;
    bool m_clampSpread;
    CSpreadData m_bulletSpread;  // degrees, across
    CSpreadData m_bulletSpreadCrouch;
    CSpreadData m_bulletSpreadIronSight;
    CSpreadData m_bulletSpreadCrouchIronSight;
    CSpreadData m_bulletSpreadJump;
    float m_bulletSpreadMovementModifier;
    float m_bulletSpreadTurnModifier;
    float m_bulletSpreadJumpingModifier;
    float m_maxSpreadBulletNumber;
    int m_reticleFadeOutMaxBulletNumber;
    float m_bulletSpreadBlindFireModifier;
    char unk_3F0[0x4E8 - 0x3F0];
    float m_stateTransitionTime;
};
FC4_OFFSET(CWeaponFireBulletProperties, m_shootingSpreadContractionSpeed, 0x39C);
FC4_OFFSET(CWeaponFireBulletProperties, m_bulletSpread, 0x3B0);
FC4_OFFSET(CWeaponFireBulletProperties, m_bulletSpreadMovementModifier, 0x3D8);
FC4_OFFSET(CWeaponFireBulletProperties, m_bulletSpreadBlindFireModifier, 0x3EC);
FC4_OFFSET(CWeaponFireBulletProperties, m_stateTransitionTime, 0x4E8);

// code/game/weapons/bulletimpact.h: a point on an entity, or in the world.
class CBulletImpact {
public:
    ndVec_tpl<float, 3> GetWorldPos() const;

    char unk_00[0x1C];
};

class CWeaponFireStrategy {
public:
    virtual void Update(float fDelta);

protected:
    void RegisterStatistic(CPawn* shooter, uint32 id, unsigned long count) __asm__("?RegisterStatistic@CWeaponFireStrategy@@IEAAXPEAVCPawn@@W4ID@Statistic@@K@Z");

public:
    char unk_08[0x20];
    CBulletImpact m_target;  // the next four are given with a shot of another player's machine (our names)
    ndVec_tpl<float, 3> m_originOffset;
    int m_givenSeed;
    bool m_isTargetGiven;
    char unk_55[0xB];
    CWeapon* m_weapon;
};

class CWeaponFireBulletStrategy : public CWeaponFireStrategy {
public:
    virtual void Update(float fDelta);
    virtual const CStringID& GetUseSignal(CPawn* shooter);
    virtual void NotifyTriggerReleased(CPawn* user);
    virtual const CStringID& GetNoUseWhenRunningSignal(CPawn* shooter);
    virtual bool FiresInBursts() const;
    virtual int GetBurstLength() const;

    // The spread for the pawn's stance. dataRatioOUT: how far it is into its sights, or 0 if the spread is to be taken as it is.
    const CSpreadData* GetActualSpreadData(CPawn* wielder, float& dataRatioOUT);

protected:
    void StopBurstSounds(CPawn* user);
    void UpdateBulletSpread(CPawn* wielder);
    void UseImpl(CPawn* shooter);

public:
    // A bullet whose ray is still to be cast, or is on its way.
    struct SDelayedBullet {
        alignas(16) char unk_00[0x2C];
        int m_index;  // among those of its shot
        char unk_30[0x10];
    };

protected:
    void ShootBullet(CPawn* shooter, unsigned long seed, SDelayedBullet& bullet);

public:
    __forceinline const CWeaponFireBulletProperties& GetProperties() const {  // our name
        return *CallVirtual<const CWeaponFireBulletProperties*>(this, 0x1C0);
    }

    char unk_68[0x58];
    const CWeaponFireBulletProperties* m_properties;
    char unk_C8[0xE8 - 0xC8];
    UniformRandom m_random;  // of the spread
    char unk_EC[0x3C4 - 0xEC];
    int m_shotsInBurst;
    char unk_3C8[0x640 - 0x3C8];
    CInterpolatingData<float> m_bulletSpreadFactor;
    CSpreadFactorStabiliser m_movementSpreadFactor;
    CSpreadFactorStabiliser m_turnSpreadFactor;
    CSpreadFactorStabiliser m_jumpSpreadFactor;
    CSpreadFactorStabiliser m_baseSpreadChangedFactor;
    float m_bulletSpreadStrategyMultiplier;
    unsigned char m_useFlags;  // 1: a shot takes ammunition
    char unk_69D[0x6C0 - 0x69D];
    ndVector<SDelayedBullet> m_delayedBullets;
};
FC4_OFFSET(CWeaponFireStrategy, m_isTargetGiven, 0x54);
FC4_OFFSET(CWeaponFireStrategy, m_weapon, 0x60);
FC4_OFFSET(CWeaponFireBulletStrategy, m_properties, 0xC0);
FC4_OFFSET(CWeaponFireBulletStrategy, m_bulletSpreadFactor, 0x640);
FC4_OFFSET(CWeaponFireBulletStrategy, m_jumpSpreadFactor, 0x670);
FC4_OFFSET(CWeaponFireBulletStrategy, m_bulletSpreadStrategyMultiplier, 0x698);

template <class T, class Iterator>
void CopyConstructRangeWith(Iterator first, Iterator last, const T& value);

// Inline in the original. What a new bullet starts with isn't set.
template <>
__forceinline void ndVector<CWeaponFireBulletStrategy::SDelayedBullet>::Resize(uint64 n) {
    if (n < Size()) {
        LessItemsCopy(Begin() + n, Size() - n);
    } else if (n > Size()) {
        uint64 added = n - Size();
        CWeaponFireBulletStrategy::SDelayedBullet *i = MoreItems(End(), added), value;
        CopyConstructRangeWith<CWeaponFireBulletStrategy::SDelayedBullet, CWeaponFireBulletStrategy::SDelayedBullet*>(i, i + added, value);
    }
}
