// code/game/weapons/weaponfirebulletstrategy.cpp (partial): the spread of bullets, in degrees across
#include "code/game/weapons/weaponfirebulletstrategy.h"
#include "code/game/pawn/pawn.h"
#include "code/game/pawn/pawninputlistener.h"

namespace {
const CStringID fire_bullet = 0x66068F29;
const CStringID no_use_when_running = 0xD292A405;  // our name
constexpr int EStanceCrouch = 1;
}  // namespace

// 180D0F2C0  weaponfirebulletstrategy.cpp:380
const CStringID& CWeaponFireBulletStrategy::GetUseSignal(CPawn*) { return fire_bullet; }

// 180D0F2F0  weaponfirebulletstrategy.cpp:391
const CStringID& CWeaponFireBulletStrategy::GetNoUseWhenRunningSignal(CPawn*) { return no_use_when_running; }

// 180D4FB00  weaponfirebulletstrategy.h:116
bool CWeaponFireBulletStrategy::FiresInBursts() const {
    int length = m_properties->m_burstLength > 0 && !m_weapon->HasBonusOfType(EBonusAttribute_FLAG_FullAuto)
                     ? m_properties->m_burstLength
                     : 0;
    return length > 0 && m_properties->m_firesInBursts;
}

// 180D4FAE0  weaponfirebulletstrategy.h:117
int CWeaponFireBulletStrategy::GetBurstLength() const { return m_properties->m_burstLength; }

// 180D2C4D0  weaponfirebulletstrategy.cpp:1631
void CWeaponFireBulletStrategy::NotifyTriggerReleased(CPawn* user) {
    const CStringID& mode = m_weapon->m_pImpl->m_commonWeaponProperties->GetFireRateMode();
    if (mode != STR_SingleShot && mode != STR_PrepareShot)
        StopBurstSounds(user);
}

// 180D12B20  weaponfirebulletstrategy.cpp:1757
const CSpreadData* CWeaponFireBulletStrategy::GetActualSpreadData(CPawn* wielder, float& dataRatioOUT) {
    dataRatioOUT = 0.0f;
    if (wielder->IsInAir() && wielder->IsFallingAndLandingEnabled() && wielder->IsPerformingJump())
        return &m_properties->m_bulletSpreadJump;
    dataRatioOUT = m_weapon->m_pImpl->m_ironsightFOV.m_fovOverrideTransitionPercent;
    if (dataRatioOUT == 0.0f && !wielder->GetSkills().m_useIronSight)
        return wielder->GetEffectiveData().m_stance == EStanceCrouch ? &m_properties->m_bulletSpreadCrouch
                                                                    : &m_properties->m_bulletSpread;
    return wielder->GetEffectiveData().m_stance == EStanceCrouch ? &m_properties->m_bulletSpreadCrouchIronSight
                                                                : &m_properties->m_bulletSpreadIronSight;
}

// 180D2C510  weaponfirebulletstrategy.cpp:1806
void CWeaponFireBulletStrategy::UpdateBulletSpread(CPawn* wielder) {
    const ndVec_tpl<float, 3>& worldSpeed = wielder->GetEffectiveData().m_worldSpeed;
    float speed = __builtin_sqrtf(worldSpeed.x * worldSpeed.x + worldSpeed.y * worldSpeed.y + worldSpeed.z * worldSpeed.z);
    CPawnBody& body = wielder->GetBody();
    float maxSpeed = body.m_walkingMaxSpeed * body.m_walkingSpeedModifier;
    if (wielder->GetSkills().m_useIronSight)
        speed = 0.0f;
    else
        speed = speed < maxSpeed ? speed : maxSpeed;

    float movementModifier = m_properties->m_bulletSpreadMovementModifier;
    float turnModifier = m_properties->m_bulletSpreadTurnModifier;
    float ratio = 0.0f;
    const CSpreadData* spread = GetActualSpreadData(wielder, ratio);
    float baseSpread = spread->m_baseSpread, maxSpread = spread->m_maxSpread;
    if (ratio != 0.0f) {
        const CSpreadData& hip = m_properties->GetSpread(wielder->GetEffectiveData().m_stance == EStanceCrouch);
        baseSpread = (baseSpread - hip.m_baseSpread) * ratio + hip.m_baseSpread;
        maxSpread = (maxSpread - hip.m_maxSpread) * ratio + hip.m_maxSpread;
    }

    bool isInIronsight =
        wielder->GetSkills().m_useIronSight && m_weapon->m_pImpl->m_ironsightFOV.m_fovOverrideTransitionPercent >= 0.75f;
    if (wielder->IsBehindCover()) {
        float modifier = isInIronsight ? 1.0f : m_properties->m_bulletSpreadBlindFireModifier;
        maxSpread *= modifier;
        baseSpread *= modifier;
    }

    const CWeapon::SWeaponImpl* impl = m_weapon->m_pImpl;
    const CWeaponAttachment* end = impl->m_attachedEntities + impl->m_attachedEntityCount;
    for (const CWeaponAttachment* attachment = impl->m_attachedEntities; attachment != end; ++attachment) {
        const CWeaponAttachmentComponent* component = attachment->GetComponent();
        if (!component || !component->m_bulletSpread.m_enabled)
            continue;
        const auto& modifiers = component->m_bulletSpread;
        movementModifier *= modifiers.m_movementModifier;
        turnModifier *= modifiers.m_turnModifier;
        maxSpread *= isInIronsight ? modifiers.m_ironsightMaxSpread : modifiers.m_maxSpread;
        baseSpread *= isInIronsight ? modifiers.m_ironsightBaseSpread : modifiers.m_baseSpread;
    }

    if (speed != 0.0f) {
        m_movementSpreadFactor.SetSpreadFactor(speed / (maxSpeed * 1.5f) * movementModifier);
        m_movementSpreadFactor.ResetStabilisationCounter(m_properties->m_movementStabilizationTime);
    }

    float lookSpeed = wielder->GetSkills().m_lookSpeedSpreadOverride;
    if (lookSpeed == 0.0f)
        lookSpeed = __builtin_fabsf(wielder->GetInputListener().m_lookLeftRight);
    if (lookSpeed != 0.0f) {
        m_turnSpreadFactor.SetSpreadFactor(lookSpeed * turnModifier);
        m_turnSpreadFactor.ResetStabilisationCounter(m_properties->m_movementStabilizationTime);
    } else {
        m_turnSpreadFactor.UpdateStabilisationInfluence();
    }

    if (wielder->IsInAir() && wielder->IsFallingAndLandingEnabled() && wielder->IsPerformingJump())
        m_jumpSpreadFactor.SetSpreadFactor(wielder->GetDistanceToGround() * 0.2f * m_properties->m_bulletSpreadJumpingModifier);
    if (!wielder->IsInAir() || !wielder->IsFallingAndLandingEnabled())
        m_jumpSpreadFactor.UpdateStabilisationInfluence();
    if (speed == 0.0f)
        m_movementSpreadFactor.UpdateStabilisationInfluence();

    // A change of the base spread doesn't show at once: what it changed by is taken off again, less and less.
    float change = baseSpread - m_weapon->m_pImpl->m_currentBaseSpread;
    if (__builtin_fabsf(change) > 0.0001f) {
        m_baseSpreadChangedFactor.SetSpreadFactor(change);
        m_baseSpreadChangedFactor.ResetStabilisationCounter(m_properties->m_stateTransitionTime);
    } else {
        m_baseSpreadChangedFactor.UpdateStabilisationInfluence();
    }

    float current = (baseSpread + m_bulletSpreadFactor.m_effective + m_movementSpreadFactor.m_spreadFactor +
                     m_turnSpreadFactor.m_spreadFactor + m_jumpSpreadFactor.m_spreadFactor) *
                    m_bulletSpreadStrategyMultiplier;
    if (current != 0.0f) {
        current = m_weapon->GetBonusWithWielder(wielder, EBonusAttribute_Accuracy, current, true);
        maxSpread = m_weapon->GetBonusWithWielder(wielder, EBonusAttribute_Accuracy, maxSpread, true);
        if (m_weapon->m_pImpl->m_ironsightFOV.m_fovOverrideTransitionPercent < 0.9f) {
            current = m_weapon->GetBonusWithWielder(wielder, EBonusAttribute_HipAccuracy, current, true);
            maxSpread = m_weapon->GetBonusWithWielder(wielder, EBonusAttribute_HipAccuracy, maxSpread, true);
        }
    }
    if (m_properties->m_clampSpread) {
        current = current <= 0.0f ? 0.0f : current;
        current = maxSpread < current ? maxSpread : current;
    }

    float movementSpread =
        m_turnSpreadFactor.m_spreadFactor + m_movementSpreadFactor.m_spreadFactor + m_jumpSpreadFactor.m_spreadFactor;
    m_weapon->m_pImpl->m_currentBulletSpread = current - m_baseSpreadChangedFactor.m_spreadFactor;
    m_weapon->m_pImpl->m_currentBaseSpread = baseSpread;
    m_weapon->m_pImpl->m_maxBulletSpread = maxSpread;
    m_weapon->m_pImpl->m_movementSpread = movementSpread;
}
