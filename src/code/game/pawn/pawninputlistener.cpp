// code/game/pawn/pawninputlistener.cpp (partial): from the look action to the angles the pawn wants. Pitch is x, yaw is z.
#include "code/game/pawn/pawninputlistener.h"
#include "code/engine/input/actionvalue.h"
#include "code/engine/terminal/terminalmanager.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/gamemodes/services/gameservices.h"
#include "code/game/weapons/mountedweapon.h"

FC4_CRT float sqrtf(float x);

namespace {
constexpr float DEG_TO_RAD = 0.017453292519943295f;
constexpr float RAD_TO_DEG = 180.0f / ndAngle<float>::PI;  // one step under the nearest float to 180 / pi
const CNoCaseStringID STR_Binoculars(0x2D75C554);  // in the original, a static of each function that uses it
}  // namespace

// code/game/pawn/pawnfirstpersoncovercomponent.h (partial)
class CPawnFirstPersonCoverComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    char unk_18[0x5A0 - 0x18];
    bool m_isActive;  // our name
};

// 180C54AA0  pawninputlistener.cpp:1359  Before the devices are read, and again after their actions came. A frame without
// game time leaves what the mouse moved unused.
void CPawnInputListener::UpdateTerminalListener(SContext&, bool preInputDriverUpdate) {
    if (preInputDriverUpdate) {
        if (m_pawn && m_pawn->m_attachedTerminal) {
            CGamerProfile* profile = CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile();
            m_gamerProfileConfig = profile ? profile->m_profileSpecificGameConfig : nullptr;
        }
        m_movementInputReceived = false;
        m_lookInputReceived = false;
        return;
    }
    if (!m_pawn)
        return;
    float deltaTime = CTimer::GetInstance()->GetFrameGameTime();
    if (m_pawn->GetSkills().m_internBool[1] & CPawnSkills::INTERN_SPRINTING)
        m_sprintTime += deltaTime;
    if (deltaTime == 0.0f)
        return;
    UpdateCameraOffset(deltaTime);
    UpdateDelayedJump(deltaTime);
    if (!CMountedWeapon::GetCurrentMountedWeapon(m_pawn))
        UpdateLook(deltaTime);
    if (!UpdateVehicle())
        UpdateSpeed(deltaTime);
    UpdateReviveSpam();
    if (m_deployWingsuitTime > 0.0f) {
        m_deployWingsuitTime -= deltaTime;
        if (m_deployWingsuitTime <= 0.0f) {
            m_deployWingsuitTime = 0.0f;
            m_bCanDeployWingsuit = true;
        }
    }
    m_wasCraftingOpen = m_pawn->GetSkills().m_craftingWheelOpen;
}

// 180C53690  pawninputlistener.cpp:1754  A stick's value is a turn rate, in half turns a second; the mouse's is the turn of
// this frame, in half turns. The stick's is averaged with the last frame's while it grows.
void CPawnInputListener::UpdateLook(float deltaTime) {
    bool isIntuitionOn = m_pawn->GetSkills().m_intuitionFactor > 0.0f;
    float slowmoFactor = CTimer::GetInstance()->GetSlowmoFactor();
    float lookTime = deltaTime;
    if (slowmoFactor > 0.0f && slowmoFactor < 1.0f && isIntuitionOn)
        lookTime = deltaTime / slowmoFactor;
    float speedMultiplier = 1.0f;
    if (CSlowMotionManager* slowMotion = CSlowMotionManager::GetInstance()) {
        if (!isIntuitionOn)
            speedMultiplier = slowMotion->GetSlowMotionAimSpeedMultiplier();
    }

    float yaw, pitch;
    float leftRight = m_lookLeftRight;
    float upDown = m_lookUpDown;
    if (m_LookIsMouseInput) {
        pitch = upDown * lookTime / deltaTime;
        yaw = leftRight * lookTime * (-1.0f / deltaTime);
    } else if (upDown * upDown + leftRight * leftRight >
               m_LastUpDown * m_LastUpDown + m_LastLeftRight * m_LastLeftRight) {
        pitch = (m_LastUpDown + upDown) * 0.5f * lookTime;
        yaw = -(m_LastLeftRight + leftRight) * 0.5f * lookTime;
    } else {
        pitch = upDown * lookTime;
        yaw = -(leftRight * lookTime);
    }
    speedMultiplier *= 180.0f;
    m_LastUpDown = upDown;
    m_LastLeftRight = leftRight;
    pitch *= speedMultiplier;  // degrees from here
    yaw *= speedMultiplier;

    CPawnDataContainer& desired = m_pawn->GetDesiredData();
    ndAngle3<float> angles = m_pawn->GetEffectiveData().m_lookAngles;
    const CPawnSkills& skills = m_pawn->GetSkills();
    if (!skills.m_inventoryWheelOpen && !skills.m_craftingWheelOpen && !skills.m_coopComWheelOpen) {
        angles[2].m_value += yaw * DEG_TO_RAD;
        if (pitch < 0.0f) {
            // looking down takes away the recoil first
            if (CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon()) {
                CRecoilInfo recoil = weapon->GetRecoil().m_desired;
                float deflection = recoil.m_deflection.m_value;
                if (__builtin_fabsf(deflection) > 1e-06f) {
                    float rest = deflection * RAD_TO_DEG + pitch;
                    if (rest >= 0.0f) {
                        pitch = 0.0f;
                    } else {
                        pitch = rest;
                        rest = 0.0f;
                    }
                    recoil.m_deflection.m_value = rest * DEG_TO_RAD;
                    weapon->GetRecoil().m_desired = recoil;
                }
            }
        }
        angles[0].m_value += pitch * DEG_TO_RAD;
    }

    if (m_followEnemy) {
        FollowEnemy(deltaTime, angles);
    } else {
        m_lastEnemyPosition[0] = m_lastEnemyPosition[1] = 0.0f;
        m_lastEnemyEntity = TEntityHandle<CEntity>();
        m_lastEnemyPosition[2] = 0.0f;
    }

    angles[0].SnapPI();
    angles[1].SnapPI();
    angles[2].SnapPI();
    desired.m_lookAngles = angles;
    desired.m_aimAngles = angles;
    desired.m_lookDistance = 100.0f;
    desired.m_aimDistance = 100.0f;
}

// 180C42EE0  pawninputlistener.cpp:2957  A flick of the stick looks for a target in its direction.
void CPawnInputListener::TestFocusFireFlickInputs(float, float, float x, float y, float length, SContext&) {
    if (m_pawn->GetSkills().m_inventoryWheelOpen)
        return;
    CWeaponsService* weapons = CWeaponsService::GetInstance();
    if (!m_focusFireFlickPressed) {
        if ((__builtin_fabsf(x) > 0.0f || __builtin_fabsf(y) > 0.0f) &&
            length > weapons->GetFocusFireFlickStickThreshold()) {
            m_focusFireFlickPressed = true;
            float* direction = m_focusFireFlickDirection;
            direction[0] = x;
            direction[1] = y;
            direction[2] = 0.0f;
            float inverse = 1.0f / sqrtf(x * x + y * y + direction[2] * direction[2]);
            direction[0] *= inverse;
            direction[1] *= inverse;
            direction[2] *= inverse;
            FindFocusFireFlickAimTarget(false);
        }
        if (!m_focusFireFlickPressed)
            return;
    }
    if (length < 0.05f)
        m_focusFireFlickPressed = false;
}

// 180C561E0  pawninputlistener.cpp:2998  Everything between the action's value and ProcessLook. For the mouse that is the
// weapon's and the game mode's multipliers. Focus fire turns to targets by itself with a mouse too, but it needs
// marksman mode, which nothing in this build switches on.
void CPawnInputListener::AimAssist(CInputAxisValue& axisValue, SContext& context, bool isMouseInput) {
    if (!m_pawn)
        return;
    CPlayerParamsService* playerParams = CPlayerParamsService::GetInstance();
    if (!playerParams)
        return;
    if (ITerminal* terminal = CTerminalManager::GetInstance()->GetFirstTerminal())
        terminal->GetInputController();
    m_pawn->GetSkills().m_zoomFOV.m_aimHelperActivated = false;
    float axisX = axisValue.GetAxisValue(0);
    float axisY = axisValue.GetAxisValue(1);
    float x = axisX, y = axisY;
    float deltaTime = CTimer::GetInstance()->GetFrameGameTime();
    InitAimAssistSettings();
    CGadget* gadget = m_pawn->GetInventoryView()->GetEquippedGadget();
    if (gadget && gadget->GetProperties()->GetCategory() == STR_Binoculars) {
        x = y = 1.0f;
        GetWeaponLookSensitivity(x, y, isMouseInput);
        axisValue.SetAxisValue(0, axisX * x);
        axisValue.SetAxisValue(1, axisY * y);
        return;
    }

    CPlayerParamsService::SMoveInputs inputs = playerParams->GetMoveInputs();
    CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon();
    if (m_enableAcceleration && !isMouseInput) {
        if ((m_pawn && m_pawn->GetSkills().m_useIronSight) ||
            (weapon && weapon->GetIronsightFOV().m_fovOverrideTransitionPercent > 1e-06f)) {
            if (inputs.m_accelerateInIronSight) {
                ApplyAimingAccelDecel(x, y, inputs.m_ironSightAccelX, inputs.m_ironSightAccelY,
                                      inputs.m_ironSightMaxChangeX, inputs.m_ironSightMaxChangeY, deltaTime);
            } else {
                m_LastLookXAccelerated = axisX;
                m_LastLookYAccelerated = axisY;
            }
        } else {
            ApplyAimingAccelDecel(x, y, inputs.m_hipAccelX, inputs.m_hipAccelY, inputs.m_hipMaxChangeX,
                                  inputs.m_hipMaxChangeY, deltaTime);
        }
    }

    float speedX, speedY;
    if (CMountedWeapon::GetCurrentMountedWeapon(m_pawn)) {
        speedX = inputs.m_maxLookSpeedMountedX;
        speedY = inputs.m_maxLookSpeedMountedY;
    } else {
        speedX = inputs.m_maxLookSpeedX;
        speedY = inputs.m_maxLookSpeedY;
    }
    float weaponX = 1.0f, weaponY = 1.0f;
    GetWeaponLookSensitivity(weaponX, weaponY, isMouseInput);
    speedX = speedX * x * weaponX;
    speedY = speedY * y * weaponY;
    x = speedX;
    y = speedY;

    bool focusFire = false;
    if (m_pawn) {
        bool drives = m_pawn->GetSkills().m_isDrivingAndShooting;
        bool lockedToSeat = drives && !m_pawn->GetSkills().m_useIronSightDesired;  // our name
        focusFire = weapon && (weapon->GetProperties()->m_canQuickFire || m_pawn->GetSkills().m_useIronSight) && !drives &&
                    weapon->GetProperties()->m_canFocusFire && m_pawn->GetSkills().m_isInMarksmanMode &&
                    !InIronsightTransition() && !lockedToSeat;
        if (!focusFire)
            m_focusFireFlickPressed = false;
        else if (!m_focusFireApplyFlickAim && !m_focusFireTarget.GetPtr())
            FindFocusFireFlickAimTarget(true);
        else
            TestFocusFireFlickInputs(speedX, speedY, speedX, speedY, sqrtf(speedY * speedY + speedX * speedX), context);
    }
    if ((speedX != 0.0f || speedY != 0.0f) && focusFire) {
        x = 0.0f;
        y = 0.0f;
    }
    ApplyAimingHelpers(weapon, deltaTime, x, y, isMouseInput);
    if (!m_pawn->GetSkills().m_isDrivingAndShooting || m_pawn->GetSkills().m_useIronSightDesired) {
        axisValue.SetAxisValue(0, x);
        axisValue.SetAxisValue(1, y);
    }
}

// 180C2D6C0  pawninputlistener.cpp:3272  For sticks only. Limits how fast the value grows, then how fast it changes. The
// parameters' names are ours.
void CPawnInputListener::ApplyAimingAccelDecel(float& x, float& y, float accelX, float accelY, float maxChangeX,
                                               float maxChangeY, float deltaTime) {
    float lastX = m_LastLookXAccelerated;
    float lastY = m_LastLookYAccelerated;
    if (x * lastX < 0.0f || __builtin_fabsf(x) <= 1e-05f)
        m_LastLookXAccelerated = 0.0f;
    if (y * lastY < 0.0f || __builtin_fabsf(y) <= 1e-05f)
        m_LastLookYAccelerated = 0.0f;

    float limitX = __builtin_fabsf(m_LastLookXAccelerated) + accelX * deltaTime;
    if (limitX >= __builtin_fabsf(x))
        limitX = __builtin_fabsf(x);
    float limitY = __builtin_fabsf(m_LastLookYAccelerated) + accelY * deltaTime;
    if (limitY >= __builtin_fabsf(y))
        limitY = __builtin_fabsf(y);
    float length = sqrtf(y * y + x * x);
    if (length != 0.0f) {
        float inverse = 1.0f / length;
        x = inverse * x;
        y = inverse * y;
        float limited = sqrtf(limitY * limitY + limitX * limitX);
        x = limited * x;
        y = limited * y;
    }

    float changeX = x - lastX;
    float changeY = y - lastY;
    float change = sqrtf(changeY * changeY + changeX * changeX);
    if (change != 0.0f) {
        float inverse = 1.0f / change;
        float stepX = maxChangeX * deltaTime;
        if (change < stepX)
            stepX = change;
        float stepY = maxChangeY * deltaTime;
        if (change < stepY)
            stepY = change;
        x = changeX * inverse * stepX + lastX;
        y = stepY * (changeY * inverse) + lastY;
    }
    m_LastLookXAccelerated = x;
    m_LastLookYAccelerated = y;
}

// 180C3A230  pawninputlistener.cpp:3354
void CPawnInputListener::ProcessLook(const CInputAxisValue& axisValue, SContext&) {
    if (axisValue.m_usedAxis < 2 || m_lookLocked)
        return;
    if (!m_lookPOVEnabled ||
        (Gear::Vector2<float>::ZERO.x == m_lookPOV.x && Gear::Vector2<float>::ZERO.y == m_lookPOV.y)) {
        float sensitivity = 1.0f, sensitivityX = 1.0f, sensitivityY = 1.0f;
        uint32 invertX = 0, invertY = 0;
        if (const CProfileSpecificGameConfig* config = m_gamerProfileConfig) {
            if (m_LookIsMouseInput) {
                sensitivity = config->m_mouseLookSensitivity;
                invertY = config->m_mouseInvertY;
            } else {
                sensitivity = config->m_lookSensitivity;
                sensitivityX = config->m_lookSensitivityX;
                sensitivityY = config->m_lookSensitivityY;
                invertX = config->m_lookInvertX;
                invertY = config->m_lookInvertY;
            }
        }
        float signX = invertX ? -1.0f : 1.0f;
        float signY = invertY ? -1.0f : 1.0f;
        m_lookLeftRight = axisValue.GetAxisValue(0) * signX;
        m_lookUpDown = axisValue.GetAxisValue(1) * signY;

        if (!CMountedWeapon::GetCurrentMountedWeapon(m_pawn)) {
            float leftRight = m_lookLeftRight, upDown = m_lookUpDown;
            CPawnDataContainer& desired = m_pawn->GetDesiredData();
            desired.m_lookStickValues[0] = leftRight;
            desired.m_lookStickValues[1] = upDown;
        }

        if (m_blockLookUpDown)
            m_lookUpDown = 0.0f;
        if (m_blockLookLeft && m_lookLeftRight < 0.0f)
            m_lookLeftRight = 0.0f;
        if (m_blockLookRight && m_lookLeftRight > 0.0f)
            m_lookLeftRight = 0.0f;
        m_lookPOV.y = axisValue.GetAxisValue(1) * signY;
        m_lookPOV.x = -(axisValue.GetAxisValue(0) * signX);

        const CPawnSkills& skills = m_pawn->GetSkills();
        if (!skills.m_zoomFOV.m_aimHelperActivated) {
            m_lookUpDown *= sensitivityY * sensitivity;
            m_lookLeftRight *= sensitivityX * sensitivity;
        }
        float aimSpeedModifier = m_pawn->GetBody().m_aimSpeedModifier;
        m_lookLeftRight *= aimSpeedModifier;
        m_lookUpDown *= aimSpeedModifier;
        if (!m_sprintLocked && skills.m_internBool[1] & CPawnSkills::INTERN_SPRINTING)
            m_lookLeftRight *= m_pawn->GetBody().m_sprintingTurnModifier;

        auto* cover = m_pawn->GetEntity().GetPtr()->GetComponent<CPawnFirstPersonCoverComponent, 2>();
        if (m_pawn->IsBehindCover() && cover && cover->m_isActive) {
            float multiplier =
                skills.m_useIronSight ? skills.m_coverLookSpeedMultiplierIronSight : skills.m_coverLookSpeedMultiplier;
            m_lookLeftRight *= multiplier;
            m_lookUpDown *= multiplier;
        }

        if (__builtin_fabsf(m_lookUpDown) > 0.1f && __builtin_fabsf(m_lookLeftRight) > 0.1f)
            m_lookPOVEnabled = false;
    }
    if (axisValue.GetAxisValue(0) != 0.0f || axisValue.GetAxisValue(1) != 0.0f)
        m_lookInputReceived = true;
}

// 180C36C20  pawninputlistener.cpp:3494  Looks another way without turning, on a pad with a hat or stick for it.
void CPawnInputListener::ProcessLookPOV(const CInputAxisValue& axisValue) {
    if (axisValue.m_usedAxis < 2)
        return;
    m_lookUpDown = 0.0f;
    m_lookLeftRight = 0.0f;
    m_lookPOV.y = axisValue.GetAxisValue(1);
    m_lookPOV.x = -axisValue.GetAxisValue(0);
    if (axisValue.GetAxisValue(0) != 0.0f || axisValue.GetAxisValue(1) != 0.0f) {
        m_pawn->GetDesiredData().m_lookAngles = ndAngle3<float>::Angle3Zero;
        m_pawn->GetDesiredData().m_aimAngles = ndAngle3<float>::Angle3Zero;
        m_lookPOVEnabled = true;
        m_lookInputReceived = true;
    }
}

// 180C2D980  pawninputlistener.cpp:4255
bool CPawnInputListener::InIronsightTransition() {
    CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon();
    if (!weapon)
        return false;
    float percent = weapon->GetIronsightFOV().m_fovOverrideTransitionPercent;
    return m_pawn->GetSkills().m_useIronSight && m_pawn->GetSkills().m_internBool[0] & 0x40 &&
           ((m_ironsightHelperEnd < 1.0f && percent == 1.0f) || (percent > m_ironsightHelperStart && percent < 1.0f)) &&
           m_pawn->GetInventoryView()->GetEquippedWeapon() != nullptr;
}

// 180C30A10  pawninputlistener.cpp:4277  The weapon's multipliers, blended on the way into its sights.
void CPawnInputListener::GetWeaponLookSensitivity(float& xSensitivityOUT, float& ySensitivityOUT, bool isMouseInput) {
    xSensitivityOUT = 1.0f;
    ySensitivityOUT = 1.0f;
    CGadget* gadget = m_pawn->GetInventoryView()->GetEquippedGadget();
    bool binoculars = gadget && gadget->GetProperties()->GetCategory() == STR_Binoculars;
    CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon();
    if (weapon ? weapon->GetProperties()->m_isMountedWeapon : !binoculars)
        return;
    const CPawnSkills& skills = m_pawn->GetSkills();
    float sensitivity = isMouseInput ? skills.m_lookSensitivityMouse : skills.m_lookSensitivity;
    float hipFire = isMouseInput ? skills.m_lookSensitivityHipFireMouse : skills.m_lookSensitivityHipFire;
    float ironSight = isMouseInput ? skills.m_lookSensitivityIronSightMouse : skills.m_lookSensitivityIronSight;
    float percent = weapon ? weapon->GetIronsightFOV().m_fovOverrideTransitionPercent : 1.0f;
    if (!skills.m_useIronSight && percent < 1e-06f && !binoculars) {
        xSensitivityOUT = sensitivity;
        ySensitivityOUT = sensitivity;
        if (weapon->BeingUsed()) {
            xSensitivityOUT *= hipFire;
            ySensitivityOUT *= hipFire;
        }
        return;
    }
    if (CGameControllerManager::GetInstance()->m_networkGame) {
        percent *= 1.3f;
        if (percent >= 1.0f)
            percent = 1.0f;
    }
    float intuition = 1.0f - skills.m_intuitionFactor;
    if (intuition < 1.0f) {
        float factor = CWeaponsService::GetInstance()->GetIntuitionIronsightLookSensitivityFactor();
        intuition = (1.0f - factor) * intuition + factor;
    }
    float blended = percent * ironSight * intuition + (1.0f - percent) * sensitivity;
    xSensitivityOUT = blended;
    ySensitivityOUT = blended;
    if (weapon) {
        float vertical = percent * skills.m_verticalLookSensitivityIronSight * intuition + (1.0f - percent);
        ySensitivityOUT = vertical * blended;
    }
}
