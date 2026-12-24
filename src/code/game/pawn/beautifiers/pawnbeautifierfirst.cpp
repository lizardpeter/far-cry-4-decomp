// code/game/pawn/beautifiers/pawnbeautifierfirst.cpp (partial): from the angles a player wants to the angles they get
#include "code/game/pawn/beautifiers/pawnbeautifierfirst.h"
#include "code/core/math/matrix.h"
#include "code/engine/terminal/terminalmanager.h"
#include "code/game/camera/camerapawncomponent.h"
#include "code/game/pawn/pawninputlistener.h"

FC4_CRT float sqrtf(float x);

namespace {
constexpr float DEG_TO_RAD = 0.017453292519943295f;
constexpr float RAD_TO_DEG = 180.0f / ndAngle<float>::PI;
constexpr float DefaultLookDownSpeed = 60.0f;  // our name

__forceinline float Clamp01(float x) { return x <= 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
__forceinline float Clamp11(float x) { return x <= -1.0f ? -1.0f : x > 1.0f ? 1.0f : x; }
}  // namespace

// code/engine/physics/characterphyscomponent.h (partial)
class CPhysCharacterControllerEntity {
public:
    __forceinline bool IsInAir() const { return CallVirtual<bool>(this, 0x268); }  // our name
};
class CCharacterPhysComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    uint32 GetSittingOnVehicle() const;  // ~0 for none

    char unk_18[0x370 - 0x18];
    CPhysCharacterControllerEntity* m_cctrl;
    char unk_378[0x570 - 0x378];
    Gear::Quaternion4<float> m_vehiclePlatformRotDif;  // how far what the pawn stands on has turned
};

// code/game/pawn/beautifiers/proceduralsway.h (partial)
class CProceduralSway {
public:
    char unk_0[0xC4];
    ndAngle3<float> m_lookAngles;  // our name
};

// 180B12880  Turns the view to a point of an entity. Only a melee attack that found its target does this.
void CPawnBeautifierFirst::SnapAtTarget(float duration, const TEntityHandle<CEntity>& target,
                                        const ndVec_tpl<float, 3>& offset, float delayBeforeStart) {
    m_snapLookAtTimer = 0.0f;
    m_snapLookAtDuration = duration;
    m_snapLookAtTarget = target;
    m_snapLookAtOffset = offset;
    m_snapDelayBeforeStart = delayBeforeStart;
}

// 180B1E370  pawnbeautifierfirst.cpp:726
void CPawnBeautifierFirst::RestoreFOV() {
    m_isFOVOverriden = false;
    CPawnSkills& skills = m_pawn->GetSkills();
    CTerminal* terminal = CTerminalManager::GetInstance()->GetTerminalFocusedOnEntity(m_pawn->GetEntity().GetId());
    if (!terminal)
        return;
    if (auto* camera = DynamicCast<CCameraPawnComponent, 5>(terminal->GetTerminalCameraMonitor().GetCamera()))
        skills.BlendAndRestoreFOV_DEPRECATED(skills.m_baseFOV, skills.m_zoomFOV, camera->GetCurrentFOV(), m_blendOutFOVTime);
}

// 180B1E430  pawnbeautifierfirst.cpp:1346
void CPawnBeautifierFirst::UpdateSnapAtTarget(float deltaTime, ndAngle3<float>& lookAngles) {
    if (m_snapLookAtTimer < m_snapLookAtDuration && m_snapLookAtTimer >= m_snapDelayBeforeStart &&
        m_snapLookAtTarget.GetPtr()) {
        float share = Clamp01(m_snapLookAtTimer / m_snapLookAtDuration);
        ndVec_tpl<float, 3> to = m_snapLookAtTarget.GetPtr()->GetMatrix().TransformPoint(m_snapLookAtOffset);
        ndVec_tpl<float, 3> from;
        m_pawn->GetBody().GetBodyPartPos(CPawnBody::BONE_CAMERA, from);
        float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
        float inverse = 1.0f / sqrtf(x * x + y * y + z * z);
        ndAngle3<float> target;
        target.SetFromDir(ndVec_tpl<float, 3>(x * inverse, y * inverse, z * inverse));
        target[0].SnapPI();
        target[1].SnapPI();
        target[2].SnapPI();
        for (int i = 0; i < 3; ++i)
            lookAngles[i] = ndAngle<float>::Lerp(share, m_previousSnapLookAtAngle[i], target[i]);
    }
    m_snapLookAtTimer += deltaTime;
    m_previousSnapLookAtAngle = lookAngles;
}

// 180B27630  pawnbeautifierfirst.cpp:513  The input isn't smoothed or scaled here. What is added or taken away: the turn
// of a vehicle, looking down in a fall, limits, sway and shakes, and the turn to a melee target.
ndAngle3<float> CPawnBeautifierFirst::ComputeLookAngles(float deltaTime) {
    CTerminal* terminal =
        CTerminalManager::GetInstance()->GetTerminalFocusedOnEntity(m_pawn->GetEntity().GetPtr()->m_ID);
    if (!terminal)
        return ndAngle3<float>::Angle3Zero;
    ndAngle3<float> angles = m_pawn->GetDesiredData().m_lookAngles;

    auto* phys = m_pawn->GetEntity().GetPtr()->GetComponent<CCharacterPhysComponent, 3>();
    if (phys && phys->GetSittingOnVehicle() != ~0u) {
        const Gear::Quaternion4<float>& turn = phys->m_vehiclePlatformRotDif;
        if (!(turn.x == 0.0f && turn.y == 0.0f && turn.z == 0.0f && turn.w == 1.0f)) {
            ndAngle3<float> turnAngles;
            turnAngles.SetFromMatrix(Matrix44_tpl<float>(turn));
            angles[2].m_value += turnAngles[2].m_value;
        }
    }

    if (__builtin_fabsf(Clamp11(m_pawn->GetInputListener().m_lookPOV.x)) > 1e-06f)
        m_timeSinceLastInput = 0.0f;
    else
        m_timeSinceLastInput = deltaTime + m_timeSinceLastInput;

    float pitch = angles[0].m_value * RAD_TO_DEG;
    bool restoreFOV = true;
    if (phys && phys->m_cctrl) {
        if (!phys->m_cctrl->IsInAir() || !(m_pawn->GetDistanceToGround() > 1.0f)) {
            m_fallingTimeSinceApex = 0.0f;
        } else {
            m_fallingTimeSinceApex = deltaTime + m_fallingTimeSinceApex;
            if (m_fallingTimeSinceApex >= m_minFallingTimeToLookDown) {
                if (m_timeSinceLastInput < m_minTimeSinceInputToLookDown) {
                    m_currentLookDownSpeed = 0.0f;
                } else {
                    float maxSpeed = DefaultLookDownSpeed;
                    if (const CCurveObj* curve = m_lookDownSpeedCurveHandle.GetPtr())
                        maxSpeed = curve->GetValue(__builtin_fabsf(m_targetLookDownAngle - pitch));
                    float speed = deltaTime * m_lookDownSpeedAccel + m_currentLookDownSpeed;
                    m_currentLookDownSpeed = maxSpeed > speed ? speed : maxSpeed;
                    float target = m_targetLookDownAngle, lookDown;
                    if (pitch >= target) {
                        lookDown = pitch - deltaTime * m_currentLookDownSpeed;
                        if (lookDown <= target)
                            lookDown = target;
                    } else {
                        lookDown = deltaTime * m_currentLookDownSpeed + pitch;
                        if (lookDown >= target)
                            lookDown = target;
                    }
                    angles[0].m_value += (lookDown - pitch) * DEG_TO_RAD;
                }
                if (m_pawn->GetDistanceToImpact() >= m_minDistanceToGroundForFOVShift) {
                    CPawnSkills& skills = m_pawn->GetSkills();
                    auto* camera = DynamicCast<CCameraPawnComponent, 5>(terminal->GetTerminalCameraMonitor().GetCamera());
                    if (camera && pitch <= m_minCameraAngleForFOVShift) {
                        float share = Clamp01((pitch - m_minCameraAngleForFOVShift) /
                                              (m_maxCameraAngleForFOVShift - m_minCameraAngleForFOVShift));
                        float percent = deltaTime < 1.0f ? deltaTime : 1.0f;
                        skills.BlendToFOV_DEPRECATED(skills.m_baseFOV, skills.m_zoomFOV, camera->GetCurrentFOV(),
                                                     ((m_maxFOVShift - m_minFOVShift) * share + m_minFOVShift) * DEG_TO_RAD,
                                                     m_blendInFOVTime, percent);
                        restoreFOV = false;
                        m_isFOVOverriden = true;
                    }
                }
            }
        }
    }
    if (restoreFOV && m_isFOVOverriden)
        RestoreFOV();

    float lowest = m_minLookAngle[0].m_value, highest = m_maxLookAngle[0].m_value;
    if (!(angles[0].m_value > lowest))
        angles[0].m_value = lowest;
    if (!(highest >= angles[0].m_value))
        angles[0].m_value = highest;
    if (m_enableYawLimits) {
        ndAngle<float> left(m_minLookAngle[2].m_value), right(m_maxLookAngle[2].m_value);
        ndAngle<float>& yaw = angles[2];
        left.Snap();
        right.Snap();
        yaw.Snap();
        bool outside = left.m_value > right.m_value
                           ? yaw.m_value > right.m_value && yaw.m_value < left.m_value
                           : yaw.m_value > right.m_value || yaw.m_value < left.m_value;
        if (outside) {
            ndAngle<float> toRight(right.m_value - yaw.m_value), toLeft(left.m_value - yaw.m_value);
            toRight.SnapPI();
            toLeft.SnapPI();
            yaw = __builtin_fabsf(toRight.m_value) > __builtin_fabsf(toLeft.m_value) ? left : right;
        }
    }

    // out with last frame's sway, in with this one's
    angles[2].m_value -= m_previousSwayAngles[2].m_value;
    angles[0].m_value -= m_previousSwayAngles[0].m_value;
    m_previousSwayAngles = m_pawn->GetProceduralSway().m_lookAngles;
    angles[0].m_value += m_previousSwayAngles[0].m_value;
    angles[2].m_value += m_previousSwayAngles[2].m_value;
    if (m_pawn->GetInventoryView()->GetEquippedWeapon() && m_pawn->GetSkills().m_useIronSight) {
        angles = angles - m_oldCamShakeOffset;
        m_oldCamShakeOffset = m_camShakeOffset;
        m_camShakeOffset = ndAngle3<float>::Angle3Zero;
        angles = angles + m_oldCamShakeOffset;
    }
    UpdateSnapAtTarget(deltaTime, angles);

    m_pawn->GetWritableEffectiveData().m_lookAngles = angles;
    m_pawn->GetDesiredData().m_lookAngles = angles;
    if (m_pawn->GetEntity().GetPtr()->IsBoundWithOwnAngles())
        m_pawn->GetEntity().GetPtr()->SetLocalAngles(
            ndAngle3<float>(ndAngle3<float>::Angle3Zero[0].m_value, ndAngle3<float>::Angle3Zero[1].m_value, angles[2].m_value));
    return ndAngle3<float>(angles[0].m_value, angles[1].m_value, angles[2].m_value + m_recoilLookAngles[2].m_value);
}
