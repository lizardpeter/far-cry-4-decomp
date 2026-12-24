// code/game/pawn/beautifiers/pawnbeautifier.h, pawnbeautifierfirst.h (partial): makes what a pawn wants into what it does,
// here for a player in first person.
#pragma once
#include "code/engine/input/curvehandle.h"
#include "code/game/pawn/pawn.h"

class CPawnBeautifier : public CEntityComponent {
public:
    CPawn* m_pawn;
    void* m_beautifierComponent;
    ndAngle3<float> m_previousSwayAngles;
    ndAngle3<float> m_recoilLookAngles;
    ndAngle3<float> m_prevRecoilLookAngles;
    char unk_4C[0xB8 - 0x4C];
};
FC4_OFFSET(CPawnBeautifier, m_previousSwayAngles, 0x28);
FC4_SIZE(CPawnBeautifier, 0xB8);

class CPawnBeautifierFirst : public CPawnBeautifier {
public:
    void SnapAtTarget(float duration, const TEntityHandle<CEntity>& target, const ndVec_tpl<float, 3>& offset,
                      float delayBeforeStart);

protected:
    virtual ndAngle3<float> ComputeLookAngles(float deltaTime);
    void UpdateSnapAtTarget(float deltaTime, ndAngle3<float>& lookAngles);
    void RestoreFOV();

    friend struct LatchAccess;  // enhanced/latch
    ndAngle3<float> m_minLookAngle;
    ndAngle3<float> m_maxLookAngle;
    bool m_enableYawLimits;
    char unk_D4[0xEC - 0xD4];
    ndAngle3<float> m_oldCamShakeOffset;
    ndAngle3<float> m_camShakeOffset;
    float m_fallingTimeSinceApex;
    float m_timeSinceLastInput;
    float m_minCameraAngleForFOVShift;  // degrees, as all of these
    float m_maxCameraAngleForFOVShift;
    float m_minDistanceToGroundForFOVShift;
    float m_minFOVShift;
    float m_maxFOVShift;
    float m_blendInFOVTime;
    float m_blendOutFOVTime;
    bool m_isFOVOverriden;
    bool m_sprinting;
    float m_sprintingTimer;
    float m_sprintingRestoreRate;
    float m_sprintingAmountPMSValue;
    float m_snapLookAtTimer;
    float m_snapLookAtDuration;
    ndAngle3<float> m_previousSnapLookAtAngle;
    TEntityHandle<CEntity> m_snapLookAtTarget;
    ndVec_tpl<float, 3> m_snapLookAtOffset;
    float m_snapDelayBeforeStart;
    float m_minTimeSinceInputToLookDown;
    float m_minFallingTimeToLookDown;
    float m_targetLookDownAngle;
    float m_currentLookDownSpeed;
    float m_lookDownSpeedAccel;
    TCurveHandle m_lookDownSpeedCurveHandle;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CPawnBeautifierFirst, m_enableYawLimits, 0xD0);
        FC4_OFFSET(CPawnBeautifierFirst, m_camShakeOffset, 0xF8);
        FC4_OFFSET(CPawnBeautifierFirst, m_isFOVOverriden, 0x128);
        FC4_OFFSET(CPawnBeautifierFirst, m_snapLookAtTarget, 0x150);
        FC4_OFFSET(CPawnBeautifierFirst, m_snapDelayBeforeStart, 0x164);
        FC4_OFFSET(CPawnBeautifierFirst, m_lookDownSpeedCurveHandle, 0x180);
    }
};
