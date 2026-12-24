// code/game/pawn/beautifiers/pawnbeautifier.cpp (partial)
#include "code/game/pawn/beautifiers/pawnbeautifier.h"
#include "code/engine/input/curvehandle.h"
#include "code/game/weapons/weapon.h"

static __forceinline float Clamp01(float x) { return x <= 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
#pragma clang diagnostic ignored "-Wundefined-var-template"  // ndAngle::AngleZero isn't reconstructed yet

static __forceinline const CCurveObj* GetCurve(void* const (&handle)[2]) {  // our name
    return reinterpret_cast<const TCurveHandle&>(handle).GetPtr();
}
static __forceinline float CountDown(float time, float deltaTime) {  // our name
    float left = time - deltaTime;
    return left <= 0.0f ? 0.0f : left;
}

// 180B25460  code/game/pawn/beautifiers/pawnbeautifier.cpp:461
// The recoil of a shot is reached over one time and lost over another, each along a curve of the weapon. What it comes
// to is an offset to the player's view, not a turn of it.
void CPawnBeautifier::UpdateRecoil(float deltaTime) {
    if (!m_pawn->IsFirstPerson()) {
        m_proceduralRecoil.Update(deltaTime, m_pawn);
        return;
    }
    CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon();
    if (!weapon)
        return;

    CRecoilInfo recoil = weapon->GetRecoil().m_desired;
    float rollDuration, recoveryTime, yOffsetRecoveryTime;
    weapon->GetModifiedRecoilValues(rollDuration, recoveryTime, yOffsetRecoveryTime);
    bool isAchieving = recoil.m_shot || m_recoilCounter != 0.0f, isRecovering = true;
    if (recoil.m_shot) {
        recoil.m_shot = false;
        m_recoilLength = recoil.m_achieveRecoilTime;
        m_recoilCounter = recoil.m_achieveRecoilTime;
        m_recoilYOffsetRecoveryTimer = 0.0f;
        m_recoilRecoveryLength = 0.0f;
        m_recoilRecoveryCounter = 0.0f;
        m_recoilRollTimer = rollDuration;
        m_prevRecoilLookAngles = m_recoilLookAngles;
        m_prevRecoilYOffset = m_recoilYOffset;
    }
    if (isAchieving) {
        isRecovering = m_recoilCounter <= deltaTime;
        if (isRecovering) {
            deltaTime -= m_recoilCounter;  // for the recovery, and also what is left for the roll
            m_recoilCounter = 0.0f;
            m_recoilRecoveryLength = recoveryTime;
            m_recoilRecoveryCounter = recoveryTime;
            m_recoilYOffsetTotalRecoveryTime = yOffsetRecoveryTime;
            m_recoilYOffsetRecoveryTimer = yOffsetRecoveryTime;
        } else {
            m_recoilCounter -= deltaTime;
        }
    }
    if (m_recoilRecoveryCounter != 0.0f)
        m_recoilRecoveryCounter = CountDown(m_recoilRecoveryCounter, deltaTime);
    if (m_recoilYOffsetRecoveryTimer != 0.0f)
        m_recoilYOffsetRecoveryTimer = CountDown(m_recoilYOffsetRecoveryTimer, deltaTime);

    if (m_recoilRollTimer != 0.0f) {
        const CCurveObj* curve = GetCurve(weapon->GetProperties()->m_recoilRollCurve);
        m_recoilLookAngles[1] =
            curve ? ndAngle<float>(curve->GetValue((rollDuration - m_recoilRollTimer) * (1.0f / rollDuration)) * recoil.m_leftRoll.m_value)
                  : ndAngle<float>::AngleZero;
        m_recoilRollTimer = CountDown(m_recoilRollTimer, deltaTime);
    } else {
        m_recoilLookAngles[1] = ndAngle<float>::AngleZero;
        recoil.m_leftRoll = ndAngle<float>::AngleZero;
        recoil.m_rightRoll = ndAngle<float>::AngleZero;
    }

    const CCurveObj* achieveCurve = GetCurve(weapon->GetProperties()->m_recoilAchieveCurve);
    if (isAchieving) {
        float share = 1.0f;
        if (m_recoilLength != 0.0f) {
            share = (m_recoilLength - m_recoilCounter) / m_recoilLength;
            if (achieveCurve)
                share = Clamp01(achieveCurve->GetValue(share));
        }
        m_recoilLookAngles[2] = ndAngle<float>::Lerp(share, m_prevRecoilLookAngles[2], recoil.m_leftNoise);
        m_recoilLookAngles[0] = ndAngle<float>::Lerp(share, m_prevRecoilLookAngles[0], recoil.m_deflection);
        m_recoilYOffset = (1.0f - share) * m_prevRecoilYOffset + recoil.m_yOffset * share;
        if (m_recoilCounter == 0.0f) {
            m_prevRecoilLookAngles = m_recoilLookAngles;
            m_prevRecoilYOffset = m_recoilYOffset;
        }
    }
    if (isRecovering) {
        const CCurveObj* recoveryCurve = GetCurve(weapon->GetProperties()->m_recoilRecoveryCurve);
        if (m_recoilRecoveryCounter != 0.0f && recoveryCurve) {
            float share = Clamp01(recoveryCurve->GetValue((m_recoilRecoveryLength - m_recoilRecoveryCounter) / m_recoilRecoveryLength));
            m_recoilLookAngles[2] = ndAngle<float>::Lerp(share, ndAngle<float>::AngleZero, m_prevRecoilLookAngles[2]);
            m_recoilLookAngles[0] = ndAngle<float>::Lerp(share, ndAngle<float>::AngleZero, m_prevRecoilLookAngles[0]);
            recoil.m_leftNoise = m_recoilLookAngles[2];
            recoil.m_rightNoise = m_recoilLookAngles[2];
            recoil.m_deflection = m_recoilLookAngles[0];
        } else {
            m_recoilLookAngles[2] = ndAngle<float>::AngleZero;
            m_recoilLookAngles[0] = ndAngle<float>::AngleZero;
        }
        const CCurveObj* yOffsetCurve = GetCurve(weapon->GetProperties()->m_recoilYOffsetRecoveryCurve);
        if (m_recoilYOffsetRecoveryTimer != 0.0f && yOffsetCurve) {
            float share = Clamp01(yOffsetCurve->GetValue((m_recoilYOffsetTotalRecoveryTime - m_recoilYOffsetRecoveryTimer) /
                                                         m_recoilYOffsetTotalRecoveryTime));
            m_recoilYOffset = share * m_prevRecoilYOffset + (1.0f - share) * 0.0f;
        } else {
            m_recoilYOffset = 0.0f;
        }
    }
    if (m_recoilYOffset != 0.0f &&
        (m_pawn->GetSkills().m_useIronSight || weapon->GetIronsightFOV().m_fovOverrideTransitionPercent > 0.0f)) {
        float offset = m_recoilYOffset > -recoil.m_maxYOffset ? m_recoilYOffset : -recoil.m_maxYOffset;
        m_recoilYOffset = recoil.m_maxYOffset < offset ? recoil.m_maxYOffset : offset;
    }

    m_pawn->GetDesiredData().m_cameraRecoilOffset = m_recoilLookAngles[1];
    const_cast<CPawnDataContainer&>(m_pawn->GetEffectiveData()).m_cameraRecoilOffset = m_recoilLookAngles[1];

    CRecoilInfo effective = recoil;
    effective.m_deflection = m_recoilLookAngles[0];
    effective.m_leftNoise = m_recoilLookAngles[2];
    effective.m_rightNoise = m_recoilLookAngles[2];
    effective.m_achieveRecoilTime = m_recoilLength;
    effective.m_leftRoll = m_recoilLookAngles[1];
    effective.m_rightRoll = m_recoilLookAngles[1];
    effective.m_yOffset = m_recoilYOffset;
    weapon->GetRecoil().m_desired = recoil;
    weapon->GetRecoil().m_effective = effective;
}

// 180B25B90  code/game/pawn/beautifiers/pawnbeautifier.cpp:676
void CPawnBeautifier::ComputeAngularSpeed(float& previousSpeed, ndAngle<float> lastAngleValue,
                                          ndAngle<float> desiredAngleValue, float deltaTime) {
    float speed = ndAngle<float>::GetShortestDif(lastAngleValue, desiredAngleValue).m_value * 57.2957764f / deltaTime;
    speed = speed > -180.0f ? speed : -180.0f;
    speed = speed > 180.0f ? 180.0f : speed;
    speed = (speed - previousSpeed) * 0.1f + previousSpeed;
    previousSpeed = ndAbs(speed) >= 0.1f ? speed : 0.0f;
}
