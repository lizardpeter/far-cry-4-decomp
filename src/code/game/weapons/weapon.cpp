// code/game/weapons/weapon.cpp (partial): the trigger, whether a shot is possible, and what others ask of a weapon.
// How a shot comes about: docs/weapons.md.
#include "code/game/weapons/weapon.h"
#include "code/engine/terminal/terminalmanager.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/gamemodes/services/gameservices.h"
#include "code/game/pawn/pawn.h"

namespace {
// Signals to the pawn's state machine
const CStringID startshooting = 0x121ADE93;
const CStringID cancelshooting = 0x8A9DC643;  // "cancel_shooting"
const CStringID stopshooting = 0x45009466;

const CNoCaseStringID ammoTypeNone = 0x7F9000CF;  // our name
}  // namespace

// code/engineservices/event/baseevent.h and code/engine/entity/entityevent.h: an event that says no more than its name
extern __declspec(dllimport) const void* const CBaseEvent_vtable[] __asm__("??_7CBaseEvent@@6B@");
extern __declspec(dllimport) const void* const CEntityEvent_vtable[] __asm__("??_7CEntityEvent@@6B@");
void SetEventName(void* event, const char* name) __asm__("?SetEventName@CBaseEvent@@QEAAXPEBD@Z");
class CNamedEntityEvent {  // our name
public:
    __forceinline explicit CNamedEntityEvent(const char* name)
        : m_vtable(CBaseEvent_vtable), m_serializationState(0), m_supportDualComp(false), m_filterFlags(1) {
        SetEventName(this, name);
        m_vtable = CEntityEvent_vtable;
    }

    const void* m_vtable;
    uint32 m_eventNameId;
    CStringID m_eventID;
    uint32 m_serializationState;
    bool m_supportDualComp;
    unsigned short m_filterFlags;
    EntityId m_targetEntityId;
};


// code/game/gamemodes/gamerules.h (partial)
class CGRQueryIsGameInProgress;
class CGameRules {
public:
    template <typename T>
    bool Query(T* query);
};
extern template bool CGameRules::Query<CGRQueryIsGameInProgress>(CGRQueryIsGameInProgress*);
class CGameModeManager : public IGameModeManager {
public:
    __forceinline static CGameModeManager* GetInstance() { return static_cast<CGameModeManager*>(ms_instance); }
    CGameRules* GetGameRules() const;
};

class CPawnNetworkComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    char unk_18[0x5C0 - 0x18];
    bool m_isSimulatingShots;  // our name
};

// The fire strategy's virtual functions that are used here (our names, after those of CWeapon that call them)
#define FIRE_STRATEGY(ret, name, offset) \
    template <typename... A>             \
    __forceinline ret name(CWeaponFireStrategy* strategy, A... args) { return CallVirtual<ret>(strategy, offset, args...); }
namespace FireStrategy {
FIRE_STRATEGY(bool, CanUse, 0x48)
FIRE_STRATEGY(void, PrepareToUse, 0x50)
FIRE_STRATEGY(const CStringID&, GetUseSignal, 0x70)
FIRE_STRATEGY(void, StopUse, 0x80)
FIRE_STRATEGY(void, OnClipAmmoChanged, 0xC8)
FIRE_STRATEGY(void, PreStopUse, 0xD0)
FIRE_STRATEGY(bool, UsesAmmo, 0xF0)
FIRE_STRATEGY(void, SetWeaponPrepared, 0x108)
FIRE_STRATEGY(const CStringID&, GetNoUseWhenRunningSignal, 0x138)
FIRE_STRATEGY(float, GetModifiedReticuleSpread, 0x150)
FIRE_STRATEGY(bool, FiresInBursts, 0x198)
FIRE_STRATEGY(int, GetBurstLength, 0x1A0)
FIRE_STRATEGY(bool, UnableToContinueShooting, 0x1A8)
}  // namespace FireStrategy

__forceinline const CWeaponPropertiesCommon* CWeapon::SWeaponImpl::GetWeaponProperties() const {
    return m_weapon->m_pImpl->m_commonWeaponProperties;
}
__forceinline CWeaponFireStrategy* CWeapon::SWeaponImpl::GetWeaponFireStrategy() const {
    return m_weapon->m_pImpl->m_fireStrategy;
}
__forceinline void CWeapon::SWeaponImpl::SetAmmoInClip(int ammoInClip) {
    if (ammoInClip != m_ammoInClip) {
        m_ammoInClip = ammoInClip;
        m_weapon->m_isNetworkDirty = true;
        FireStrategy::OnClipAmmoChanged(m_fireStrategy);
    }
}

// 180D25E10  weapon.cpp:785
bool CWeapon::SWeaponImpl::IsInSimulationMode() const {
    CPawn* wielder = m_weapon->GetWielder();
    if (!wielder)
        return false;
    auto* network = wielder->GetEntity().GetPtr()->GetComponent<CPawnNetworkComponent, 3>();
    return network ? network->m_isSimulatingShots : false;
}

// 180D10E10  weapon.cpp:2077
bool CWeapon::SWeaponImpl::IsInIronsightTransition(CPawn* wielder) {
    bool useIronsight = wielder->GetSkills().m_useIronSight;
    float percent = m_weapon->m_pImpl->m_ironsightFOV.m_fovOverrideTransitionPercent;
    return useIronsight ? percent < 1.0f : percent > 0.0f;
}

// 180D26380  weapon.cpp:2086
bool CWeapon::SWeaponImpl::CanShoot(float expectedFireTime, bool sendNoAmmoSignal) {
    if (!m_fireStrategy || !FireStrategy::CanUse(m_fireStrategy))
        return false;
    if (m_reliability <= 0.0f || m_lockWeaponUse || m_jamCounter > 0)
        return false;
    if (GetWeaponProperties()->m_controlsSpeedOfShootAnims && !m_weapon->IsReadyToUse(expectedFireTime))
        return false;
    CPawn* wielder = m_weapon->GetWielder();
    if (!wielder || wielder->GetSkills().m_internBool[0] & 8)
        return false;
    if (!wielder->IsAI() && wielder->m_ghostActive)
        return false;
    if ((!CGameControllerManager::GetInstance()->m_networkGame ||
         CTerminalManager::GetInstance()->IsFocusedOn(wielder->GetEntity())) &&
        !GetWeaponProperties()->m_isMountedWeapon && wielder->IsBehindCover()) {
        if (!wielder->HasClearedCover())
            return false;
        if (!m_commonWeaponProperties->m_canShootDuringIronsightTransitionInCover && IsInIronsightTransition(wielder))
            return false;
    }

    bool isSimulated = IsInSimulationMode();
    if ((FireStrategy::UsesAmmo(m_fireStrategy) && m_ammoInClip <= 0) ||
        FireStrategy::UnableToContinueShooting(GetWeaponFireStrategy())) {
        bool isOurs = (wielder->IsAI() && (!CGameControllerManager::GetInstance()->m_networkGame ||
                                           CSessionManager::GetInstance()->IsHostingCurrentSession())) ||
                      CTerminalManager::GetInstance()->IsFocusedOn(wielder->GetEntity());
        if ((GetWeaponProperties()->GetFireStrategy() != CWeaponProperties::minigun ||
             FireStrategy::UnableToContinueShooting(GetWeaponFireStrategy())) &&
            !wielder->GetInventoryView()->HasUnlimitedAmmo() && !isSimulated && isOurs) {
            if (sendNoAmmoSignal) {
                const CNoCaseStringID& ammoType = m_commonWeaponProperties->m_ammoType;
                if (wielder->GetInventoryView()->GetAmmo(ammoType, ESpecialAmmoType_All) == 0) {
                    CNamedEntityEvent event("no_more_ammo");
                    CallVirtual<void>(wielder->GetEntity().GetPtr(), 0x58, &event);  // OnEvent
                }
            }
            return false;
        }
    }
    if (NeedsPrepare() && !isSimulated)
        return false;
    return m_commonWeaponProperties->m_canShootDuringIronsightTransition ||
           !CTerminalManager::GetInstance()->IsFocusedOn(wielder->GetEntity()) || !IsInIronsightTransition(wielder);
}

// 180D10E70  weapon.cpp:3374  Returns how many there were.
int CWeapon::SWeaponImpl::WithdrawClipAmmo(int count) {
    if (count <= 0)
        return 0;
    if (m_ammoInClip < count)
        count = m_ammoInClip;
    SetAmmoInClip(m_ammoInClip - count);
    return count;
}

// 180D27DA0  weapon.cpp:3838  Every frame, with the value of the player's trigger or mouse button.
void CWeapon::SWeaponImpl::UpdateTrigger(CPawn* user, float triggerValue) {
    float pressThreshold = m_commonWeaponProperties->m_fireTriggerPressThreshold;
    float releaseThreshold = pressThreshold - 0.1f >= 0.05f ? pressThreshold - 0.1f : 0.05f;
    if (triggerValue < releaseThreshold || FireStrategy::UnableToContinueShooting(GetWeaponFireStrategy()))
        NotifyTriggerReleased(user);
    else if (triggerValue > pressThreshold && !m_triggerReleaseRequired)
        NotifyTriggerPressed(user);
}

// 180D11190  weapon.cpp:3854
void CWeapon::SWeaponImpl::NotifyTriggerPressed(CPawn* user) {
    user->GetStateMachineDriver()->Signal(startshooting);
    user->GetSkills().m_useTriggerDesired = true;
    m_triggerPressed = true;
    user->TryAbortHealing();
}

// 180D19530  weapon.cpp:3872
void CWeapon::SWeaponImpl::NotifyTriggerReleased(CPawn* user) {
    if (m_triggerPressed) {
        if (!m_commonWeaponProperties->m_controlsSpeedOfShootAnims)
            user->GetStateMachineDriver()->Signal(cancelshooting);
        if (!FireStrategy::FiresInBursts(GetWeaponFireStrategy()))
            user->GetStateMachineDriver()->Signal(stopshooting);
        user->GetSkills().m_useTriggerDesired = false;
        m_triggerPressed = false;
        CWeaponsService::GetInstance()->OnTriggerReleased(CTimer::GetInstance()->GetGameTime());
    }
    m_triggerReleaseRequired = false;
}

// 180D112B0  weapon.cpp:4362
float CWeapon::SWeaponImpl::ComputeSelfDamagePerShot(CPawn* shooter) {
    float damage = 0.0f;
    int maxAmmoInClip = GetMaxAmmoInClip();
    if (m_commonWeaponProperties->m_clipsForSelfDestruct && maxAmmoInClip > 0)
        damage = m_maxReliability / (float)(long long)m_commonWeaponProperties->m_clipsForSelfDestruct / (float)maxAmmoInClip;
    return m_weapon->GetBonusWithWielder(shooter, EBonusAttribute_Degradation, damage, false);
}

// 180D808B0  weapon.cpp:4955
void CWeapon::Update(float deltaTime, EEntityUpdateFlags) {
    m_pImpl->Update(deltaTime);
    CPawn* wielder = GetWielder();
    if (wielder && !wielder->IsAI() &&
        CGameModeManager::GetInstance()->GetGameRules()->Query<CGRQueryIsGameInProgress>(nullptr) &&
        m_pImpl->m_isEquipped) {
        m_pImpl->m_timeEquipped += deltaTime;
        m_statisticEquippedTime += deltaTime;
    }
}

// 180D0E530  weapon.cpp:5034
bool CWeapon::IsEquipped() { return m_pImpl->m_isEquipped; }

// 180D19C90  weapon.cpp:5063
bool CWeapon::IsReloadRequired() { return m_pImpl->IsReloadRequired(); }

// 180D28060  weapon.cpp:5087
void CWeapon::Use(CPawn* pawn) { m_pImpl->Shoot(pawn); }

// 180D28070  weapon.cpp:5093
bool CWeapon::CanUse(float expectedFireTime) {
    return m_pImpl->CanShoot(expectedFireTime, false) && CallVirtual<bool>(this, 0x1B8);
}

// 180D280B0  weapon.cpp:5106
bool CWeapon::SendNoMoreAmmoSignalIfUnusable(float expectedFireTime) { return m_pImpl->CanShoot(expectedFireTime, true); }

// 180D0E560  weapon.cpp:5122  Shots a minute.
float CWeapon::GetUseRate() {
    return m_pImpl->m_fireRateOverride != -1.0f ? m_pImpl->m_fireRateOverride : m_pImpl->m_commonWeaponProperties->m_fireRate;
}

// 180D0E590  weapon.cpp:5128
void CWeapon::SetUseRateOverride(float fireRate) { m_pImpl->m_fireRateOverride = fireRate; }

// 180D0E5A0  weapon.cpp:5134
const CStringID& CWeapon::GetUseSignal(CPawn* user) { return FireStrategy::GetUseSignal(m_pImpl->m_fireStrategy, user); }

// 180D0E5C0  weapon.cpp:5144
const CStringID& CWeapon::GetNoUseWhenRunningSignal(CPawn* user) {
    return FireStrategy::GetNoUseWhenRunningSignal(m_pImpl->m_fireStrategy, user);
}

// 180D0E610  weapon.cpp:5202
void CWeapon::PrepareToUse(CPawn* user) { FireStrategy::PrepareToUse(m_pImpl->m_fireStrategy, user); }

// 180D280C0  weapon.cpp:5208
void CWeapon::UpdateTrigger(CPawn* user, float triggerValue) { m_pImpl->UpdateTrigger(user, triggerValue); }

// 180D0E630  weapon.cpp:5226
void CWeapon::PreStopUse(CPawn* user) { FireStrategy::PreStopUse(m_pImpl->m_fireStrategy, user); }

// 180D0E650  weapon.cpp:5231
void CWeapon::StopUse(CPawn* user) { FireStrategy::StopUse(m_pImpl->m_fireStrategy, user); }

// 180D0E670  weapon.cpp:5237
bool CWeapon::IsJammed() const { return m_pImpl->m_jamCounter > 0; }

// 180D0E690  weapon.cpp:5249
int CWeapon::GetAmmoInClip() const { return m_pImpl->m_ammoInClip; }

// 180D11590  weapon.cpp:5255
void CWeapon::SetAmmoInClip(int ammoInClip) { m_pImpl->SetAmmoInClip(ammoInClip); }

// 180D0E6A0  weapon.cpp:5261
int CWeapon::GetConsecutiveShots() const { return m_pImpl->m_consecutiveShots; }

// 180D0E6B0  weapon.cpp:5267
void CWeapon::ResetConsecutiveShots() { m_pImpl->m_consecutiveShots = 0; }

// 180D115D0  weapon.cpp:5280
int CWeapon::WithdrawClipAmmo(int count) { return m_pImpl->WithdrawClipAmmo(count); }

// 180D11600  weapon.cpp:5326
bool CWeapon::IsSingleShot() const {
    const CStringID& mode = m_pImpl->m_commonWeaponProperties->GetFireRateMode();
    return mode == STR_SingleShot || mode == STR_PrepareShot;
}

// 180D11630  weapon.cpp:5332
bool CWeapon::NeedsPrepare() const {
    return m_pImpl->m_commonWeaponProperties->GetFireRateMode() == STR_PrepareShot && !m_pImpl->m_preparedForUse;
}

// 180D0E770  weapon.cpp:5344
void CWeapon::SetWeaponPrepared() {
    if (!m_pImpl->m_preparedForUse) {
        m_pImpl->m_preparedForUse = true;
        FireStrategy::SetWeaponPrepared(m_pImpl->m_fireStrategy);
    }
}

// 180D0E830  weapon.cpp:5468
float CWeapon::GetBusyDuration() {
    float duration = m_pImpl->m_commonWeaponProperties->m_busyDuration;
    return duration != 0.0f ? GetBonusWithWielder(EBonusAttribute_BusyDuration, duration, true) : CEquipmentBase::GetBusyDuration();
}

// 180D0E8F0  weapon.cpp:5545
float CWeapon::GetCurrentBaseSpread() { return m_pImpl->m_currentBaseSpread; }

// 180D119A0  weapon.cpp:5552
float CWeapon::GetCurrentBulletSpreadForReticuleDisplay() const {
    return FireStrategy::GetModifiedReticuleSpread(m_pImpl->GetWeaponFireStrategy(), m_pImpl->m_currentBulletSpread);
}

// 180D0E900  weapon.cpp:5558
float CWeapon::GetCurrentBulletSpread() const { return m_pImpl->m_currentBulletSpread; }

// 180D0E910  weapon.cpp:5565
float CWeapon::GetMaxBulletSpread() const { return m_pImpl->m_maxBulletSpread; }

// 180D0E920  weapon.cpp:5572
float CWeapon::GetMovementSpread() const { return m_pImpl->m_movementSpread; }

// 180D0EBF0  weapon.cpp:5886
CPawnFOV& CWeapon::GetIronsightFOV() const { return m_pImpl->m_ironsightFOV; }

// 180D0EC00  weapon.cpp:5892
CPawnFOV& CWeapon::GetIronsightNearFOV() const { return m_pImpl->m_ironsightNearFOVDegrees; }

// 180D0EC10  weapon.cpp:5962
CInterpolatingData<CRecoilInfo>& CWeapon::GetRecoil() { return m_pImpl->m_recoil; }

// 180D0EC60  weapon.cpp:6123
float CWeapon::GetTimeSinceLastShot() const { return m_pImpl->m_timeSinceLastShoot; }

// 180D28BF0  weapon.cpp:6606
void CWeapon::GetModifiedRecoilValues(float& rollDuration, float& recoveryTime, float& yOffsetRecoveryTime) const {
    const SWeaponImpl* impl = m_pImpl;
    const CWeaponPropertiesCommon* properties = impl->m_commonWeaponProperties;
    recoveryTime = properties->m_recoilRecoveryTime;
    rollDuration = properties->m_recoilRollDuration;
    yOffsetRecoveryTime = properties->m_recoilYOffsetRecoveryTime;
    const CWeaponAttachment* end = impl->m_attachedEntities + impl->m_attachedEntityCount;
    for (const CWeaponAttachment* attachment = impl->m_attachedEntities; attachment != end; ++attachment) {
        const CWeaponAttachmentComponent* component = attachment->GetComponent();
        if (component && component->m_recoil.m_enabled) {
            float recovery = component->m_recoil.m_recoveryTime * recoveryTime;
            recoveryTime = recovery < 0.0f ? 0.0f : recovery;
            float roll = component->m_recoil.m_rollDurationAdd + rollDuration;
            rollDuration = roll < 0.0f ? 0.0f : roll;
            float yOffset = component->m_recoil.m_yOffsetRecoveryTime * yOffsetRecoveryTime;
            yOffsetRecoveryTime = yOffset < 0.0f ? 0.0f : yOffset;
        }
    }
    CPawn* wielder = GetWielder();
    if (wielder && wielder->GetSkills().m_useIronSight)
        recoveryTime = m_pImpl->m_commonWeaponProperties->m_ironsightRecoilFactor * recoveryTime;
}

// 180D0EF30  weapon.cpp:6962
int CWeapon::GetBurstLength() const { return FireStrategy::GetBurstLength(m_pImpl->m_fireStrategy); }
