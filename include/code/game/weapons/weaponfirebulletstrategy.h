// code/game/weapons/weaponfirebulletstrategy.h (partial), and what it needs of its bases and properties
#pragma once
#include "code/game/pawn/beautifiers/spreadfactorstabiliser.h"
#include "code/game/weapons/weapon.h"

class CWeaponFireBulletProperties {
public:
    __forceinline const CSpreadData& GetSpread(bool isCrouched) const { return isCrouched ? m_bulletSpreadCrouch : m_bulletSpread; }  // our name

    char unk_00[0x380];
    int m_burstLength;
    bool m_firesInBursts;
    char unk_385[0x39C - 0x385];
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

class CWeaponFireStrategy {
public:
    virtual void Update(float fDelta);

    char unk_08[0x58];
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

public:
    char unk_68[0x58];
    const CWeaponFireBulletProperties* m_properties;
    char unk_C8[0x640 - 0xC8];
    CInterpolatingData<float> m_bulletSpreadFactor;
    CSpreadFactorStabiliser m_movementSpreadFactor;
    CSpreadFactorStabiliser m_turnSpreadFactor;
    CSpreadFactorStabiliser m_jumpSpreadFactor;
    CSpreadFactorStabiliser m_baseSpreadChangedFactor;
    float m_bulletSpreadStrategyMultiplier;
};
FC4_OFFSET(CWeaponFireBulletStrategy, m_properties, 0xC0);
FC4_OFFSET(CWeaponFireBulletStrategy, m_bulletSpreadFactor, 0x640);
FC4_OFFSET(CWeaponFireBulletStrategy, m_jumpSpreadFactor, 0x670);
FC4_OFFSET(CWeaponFireBulletStrategy, m_bulletSpreadStrategyMultiplier, 0x698);
