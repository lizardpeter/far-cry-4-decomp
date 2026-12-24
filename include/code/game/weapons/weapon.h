// code/game/weapons/weapon.h (partial)
#pragma once
#include "code/core/math/vector.h"
#include "code/core/strings/stringid.h"
#include "code/game/pawn/equipment/equipmentbase.h"
#include "code/game/pawn/pawnfov.h"

class CWeaponFireStrategy;

class CRecoilInfo {
public:
    ndAngle<float> m_deflection;
    ndAngle<float> m_leftNoise, m_rightNoise;
    float m_achieveRecoilTime;
    bool m_shot;
    ndAngle<float> m_leftRoll, m_rightRoll;
    float m_yOffset, m_maxYOffset;
    void* m_yOffsetCurve[2];
};
FC4_SIZE(CRecoilInfo, 0x38);
template <class T>
class CInterpolatingData {
public:
    T m_desired;
    T m_effective;
};

// code/game/weapons/weaponpropertiescommon.h: every file that includes it has copies of its own.
static const CStringID STR_SingleShot = 0x21E3C14B;
static const CStringID STR_PrepareShot = 0x6D07A7C0;

class CWeaponPropertiesCommon {
public:
    // Named by the lists below.
    __forceinline const CStringID& GetFireRateMode() const { return m_fireRateModeList[m_fireRateMode]; }     // our names
    __forceinline const CStringID& GetFireStrategy() const { return m_fireStrategyList[m_fireStrategy]; }

    char unk_00[0x70];
    int m_fireRateMode;
    float m_fireRate;  // shots a minute
    bool m_controlsSpeedOfShootAnims;
    float m_busyDuration;
    char unk_80[8];
    float m_fireTriggerPressThreshold;
    char unk_8C[0xE4 - 0x8C];
    float m_recoilRecoveryTime;
    float m_recoilYOffsetRecoveryTime;
    char unk_EC[0x170 - 0xEC];
    void* m_recoilRollCurve[2];  // TCurveHandle, as the next three
    void* m_recoilAchieveCurve[2];
    void* m_recoilRecoveryCurve[2];
    void* m_recoilYOffsetRecoveryCurve[2];
    float m_recoilRollDuration;
    char unk_1B4[8];
    int m_fireStrategy;
    char unk_1C0[0x1EC - 0x1C0];
    CNoCaseStringID m_ammoType;
    char unk_1F0[4];
    int m_ammoPerShot;
    char unk_1F8[0x210 - 0x1F8];
    uint32 m_clipsForSelfDestruct;
    char unk_214[0x384 - 0x214];
    float m_ironsightRecoilFactor;
    char unk_388[0x414 - 0x388];
    bool m_canShootDuringIronsightTransition;
    bool m_canIronsightTransitionWhileShooting;
    bool m_canShootDuringIronsightTransitionInCover;
    char unk_417[0x430 - 0x417];
    bool m_canFocusFire;
    bool m_canQuickFire;
    char unk_432[0x1134 - 0x432];
    CStringID m_ironsightBone;  // the reticle: shots go through it
    char unk_1138[0x117C - 0x1138];
    bool m_isMountedWeapon;
    char unk_117D[0x11A8 - 0x117D];
    bool m_hasInfiniteClip;  // our name

private:
    static __declspec(dllimport) const CStringID m_fireRateModeList[];
    static __declspec(dllimport) const CStringID m_fireStrategyList[];
};
FC4_OFFSET(CWeaponPropertiesCommon, m_fireRateMode, 0x70);
FC4_OFFSET(CWeaponPropertiesCommon, m_fireTriggerPressThreshold, 0x88);
FC4_OFFSET(CWeaponPropertiesCommon, m_recoilRollDuration, 0x1B0);
FC4_OFFSET(CWeaponPropertiesCommon, m_fireStrategy, 0x1BC);
FC4_OFFSET(CWeaponPropertiesCommon, m_ammoType, 0x1EC);
FC4_OFFSET(CWeaponPropertiesCommon, m_ironsightRecoilFactor, 0x384);
FC4_OFFSET(CWeaponPropertiesCommon, m_canShootDuringIronsightTransition, 0x414);
FC4_OFFSET(CWeaponPropertiesCommon, m_isMountedWeapon, 0x117C);

// code/game/weapons/weaponproperties.h
class CWeaponProperties {
public:
    static __declspec(dllimport) const CStringID minigun;
};

// code/game/component/weaponattachmentcomponent.h: what an attachment changes. Multipliers unless noted.
class CWeaponAttachmentComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    bool IsReticleActive() const;
    bool GetReticleWorldPosition(ndVec_tpl<float, 3>& pos) const;

    char unk_18[0x5C - 0x18];
    struct {
        bool m_enabled;
        float m_recoveryTime;
        char unk_08[0xC];
        float m_rollDurationAdd;
        char unk_18[0x20];
        float m_yOffsetRecoveryTime;
    } m_recoil;  // our names, as the next
    struct {
        float m_baseSpread, m_maxSpread;
        float m_ironsightBaseSpread, m_ironsightMaxSpread;
        float m_movementModifier;
        float m_turnModifier;
        float m_maxSpreadBulletNumber;
        bool m_enabled;
    } m_bulletSpread;
};
FC4_OFFSET(CWeaponAttachmentComponent, m_recoil.m_rollDurationAdd, 0x70);
FC4_OFFSET(CWeaponAttachmentComponent, m_recoil.m_yOffsetRecoveryTime, 0x94);
FC4_OFFSET(CWeaponAttachmentComponent, m_bulletSpread.m_enabled, 0xB4);

// One of a weapon's attachments and its entity.
class CWeaponAttachment {
public:
    __forceinline CWeaponAttachmentComponent* GetComponent() const {  // our name
        CEntity* entity = m_entity.GetPtr();
        return entity ? entity->GetComponent<CWeaponAttachmentComponent, 2>() : nullptr;
    }

    char unk_00[0x10];
    TEntityHandle<CEntity> m_entity;
    char unk_18[0xE8];
};
FC4_SIZE(CWeaponAttachment, 0x100);

class CWeapon : public CEquipmentBase {
public:
    struct SWeaponImpl {
        bool IsInSimulationMode() const;
        bool IsInIronsightTransition(CPawn* wielder);
        bool CanShoot(float expectedFireTime, bool sendNoAmmoSignal);
        void Shoot(CPawn* shooter);
        void Update(float fDelta);
        int WithdrawClipAmmo(int count);
        bool IsReloadRequired();
        bool UsesAmmo();
        void UpdateTrigger(CPawn* user, float triggerValue);
        void NotifyTriggerPressed(CPawn* user);
        void NotifyTriggerReleased(CPawn* user);
        float ComputeSelfDamagePerShot(CPawn* shooter);
        int GetMaxAmmoInClip();
        bool NeedsPrepare() const;

        __forceinline void SetAmmoInClip(int ammoInClip);
        __forceinline const CWeaponPropertiesCommon* GetWeaponProperties() const;  // our names, as the next
        __forceinline CWeaponFireStrategy* GetWeaponFireStrategy() const;

        bool GetWeaponOrAttachementBoneLocalPos(const CStringID& bone, ndVec_tpl<float, 3>* pos) const;

        char unk_00[0x1C];
        int m_shotsCounterInCover;  // our names, as the next
        int m_shotsCounterWithoutCover;
        char unk_24[0x3C - 0x24];
        int m_hitsCounterWithoutCover;
        int m_hitsCounterInCover;
        char unk_44[0x10];
        float m_timeEquipped;
        char unk_58[8];
        CWeapon* m_weapon;
        const CWeaponPropertiesCommon* m_commonWeaponProperties;
        char m_inventoryView[8];
        float m_reliability;
        float m_maxReliability;
        float m_fireRateOverride;  // -1: none
        CInterpolatingData<CRecoilInfo> m_recoil;
        int m_jamCounter;
        uint32 m_safeClipsCounter;
        int m_jammingBullet;
        int m_ammoInClip;
        int m_consecutiveShots;
        int m_rememberedAmmoInClip;
        char unk_110[0x10];
        CWeaponFireStrategy* m_fireStrategy;
        char unk_128[0x248 - 0x128];
        bool m_autoReload;
        bool m_indestructible;
        bool m_lockWeaponUse;
        bool m_triggerPressed;
        bool m_triggerReleaseRequired;
        bool m_preparedForUse;
        float m_timeSinceLastShoot;
        ndVec_tpl<float, 3> m_posOnLastShoot;
        ndAngle<float> m_angleOnLastShoot;
        float m_currentBulletSpread;
        float m_maxBulletSpread;
        float m_currentBaseSpread;
        float m_movementSpread;
        char unk_274[0x32C - 0x274];
        ndAngle3<float> m_aimAngles;  // our names: seen from the camera, if it isn't straight ahead
        char unk_338[0x344 - 0x338];
        bool m_hasAimAngles;
        char unk_345[0x3B0 - 0x345];
        CPawnFOV m_ironsightFOV;
        CPawnFOV m_ironsightNearFOVDegrees;
        char unk_410[0x18];
        CWeaponAttachment* m_attachedEntities;  // a vector
        unsigned int m_attachedEntityCount;
        char unk_434[0x1C];
        bool m_isEquipped;
    };

    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual float GetUseRate();
    virtual void Use(CPawn* pawn);
    virtual bool CanUse(float expectedFireTime);
    virtual const CStringID& GetUseSignal(CPawn* user);
    virtual const CStringID& GetNoUseWhenRunningSignal(CPawn* user);
    virtual void StopUse(CPawn* user);

    bool IsEquipped();
    bool IsReloadRequired();
    CWeaponAttachmentComponent* GetReticleAttachment() const;
    bool SendNoMoreAmmoSignalIfUnusable(float expectedFireTime);
    void SetUseRateOverride(float fireRate);
    void PrepareToUse(CPawn* user);
    void UpdateTrigger(CPawn* user, float triggerValue);
    void PreStopUse(CPawn* user);
    bool IsJammed() const;
    int GetAmmoInClip() const;
    void SetAmmoInClip(int ammoInClip);
    int GetConsecutiveShots() const;
    void ResetConsecutiveShots();
    int WithdrawClipAmmo(int count);
    bool IsSingleShot() const;
    bool NeedsPrepare() const;
    void SetWeaponPrepared();
    float GetCurrentBaseSpread();
    float GetCurrentBulletSpreadForReticuleDisplay() const;
    float GetCurrentBulletSpread() const;
    float GetMaxBulletSpread() const;
    float GetMovementSpread() const;
    CPawnFOV& GetIronsightFOV() const;
    CPawnFOV& GetIronsightNearFOV() const;
    CInterpolatingData<CRecoilInfo>& GetRecoil();
    float GetTimeSinceLastShot() const;
    void GetModifiedRecoilValues(float& rollDuration, float& recoveryTime, float& yOffsetRecoveryTime) const;
    int GetBurstLength() const;

    const CWeaponPropertiesCommon* GetProperties() const;
    __forceinline bool BeingUsed() const { return CallVirtual<bool>(this, 0x160); }
    ndVec_tpl<float, 3> GetCameraOffset() const;
    void SetCameraOffset(const ndVec_tpl<float, 3>& offset);
    ndVec_tpl<float, 3> GetCameraOffsetIronsight() const;
    void SetCameraOffsetIronsight(const ndVec_tpl<float, 3>& offset);

protected:
    virtual float GetBusyDuration();

public:
    char unk_90[8];
    float m_statisticEquippedTime;
    bool m_isNetworkDirty;  // our name
    SWeaponImpl* m_pImpl;
};
FC4_OFFSET(CWeapon, m_statisticEquippedTime, 0x98);
FC4_OFFSET(CWeapon, m_isNetworkDirty, 0x9C);
FC4_OFFSET(CWeapon, m_pImpl, 0xA0);
FC4_OFFSET(CWeapon::SWeaponImpl, m_timeEquipped, 0x54);
FC4_OFFSET(CWeapon::SWeaponImpl, m_recoil, 0x88);
FC4_OFFSET(CWeapon::SWeaponImpl, m_jamCounter, 0xF8);
FC4_OFFSET(CWeapon::SWeaponImpl, m_fireStrategy, 0x120);
FC4_OFFSET(CWeapon::SWeaponImpl, m_timeSinceLastShoot, 0x250);
FC4_OFFSET(CWeapon::SWeaponImpl, m_movementSpread, 0x270);
FC4_OFFSET(CWeapon::SWeaponImpl, m_ironsightFOV, 0x3B0);
FC4_OFFSET(CWeapon::SWeaponImpl, m_attachedEntityCount, 0x430);
FC4_OFFSET(CWeapon::SWeaponImpl, m_isEquipped, 0x450);
