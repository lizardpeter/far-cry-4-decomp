// code/game/weapons/mountedweaponinputlistener.cpp (partial)
#include "code/game/weapons/mountedweaponinputlistener.h"
#include "code/core/math/matrix.h"
#include "code/engine/input/actionvalue.h"
#include "code/engine/input/curvehandle.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/weapons/mountedweapon.h"

namespace {
constexpr float DEG_TO_RAD = 0.017453292519943295f;
constexpr float RAD_TO_DEG = 180.0f / ndAngle<float>::PI;

constexpr uint32 Signal_look_mw = 0xA64F4C06;
constexpr uint32 Signal_mortar_aiming_update = 0x4F26202E;
constexpr uint32 Signal_AimStart = 0x91BEED6E;  // our names: the state machine's, which has no text for them
constexpr uint32 Signal_AimEnd = 0xA566C5BE;
}  // namespace

// 180CE9F70  mountedweaponinputlistener.cpp:57
void CMountedWeaponInputListener::Execute(const CActionValue& actionValue, SContext& context) {
    if (!context.unk_8)
        return;
    const CInputAxisValue& axis = actionValue.m_axisValue;
    if (actionValue.m_signal == Signal_look_mw) {
        CPawn* user = m_mountedWeapon->GetUser();
        if (!user)
            return;
        CGamerProfile* profile = CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile();
        const CProfileSpecificGameConfig* config = profile ? profile->m_profileSpecificGameConfig : nullptr;
        float sensitivity, sensitivityX = 1.0f, sensitivityY = 1.0f, signX = 1.0f, signY = 1.0f;
        if (actionValue.m_isMouseInput) {
            sensitivity = config->m_mouseLookSensitivity;
            if (config->m_mouseInvertY)
                signY = -1.0f;
        } else {
            sensitivity = config->m_lookSensitivity;
            sensitivityX = config->m_lookSensitivityX;
            sensitivityY = config->m_lookSensitivityY;
            if (config->m_lookInvertX)
                signX = -1.0f;
            if (config->m_lookInvertY)
                signY = -1.0f;
        }
        m_lookLR = m_lookLRSource = -(axis.GetAxisValue(0) * signX);
        m_lookUD = m_lookUDSource = axis.GetAxisValue(1) * signY;
        m_lookStickX = -(axis.GetAxisValue(0) * signX);
        m_lookStickY = axis.GetAxisValue(1) * signY;
        const CMountedWeapon::SProperties* properties = m_mountedWeapon->m_properties;
        if (const CCurveObj* curve = properties->m_yawSensitivityCurve.GetPtr())
            sensitivityX *= curve->GetValue(__builtin_fabsf(m_lookLR));
        if (const CCurveObj* curve = properties->m_pitchSensitivityCurve.GetPtr())
            sensitivityY *= curve->GetValue(__builtin_fabsf(m_lookUD));
        if (!user->GetSkills().m_zoomFOV.m_aimHelperActivated) {
            m_lookLR = m_lookLRSource = sensitivityX * sensitivity * m_lookLR;
            m_lookUD = m_lookUDSource = sensitivityY * sensitivity * m_lookUD;
        }
    } else if (actionValue.m_signal == Signal_mortar_aiming_update) {
        float value = axis.GetAxisValue(0);
        if (value > 0.5f) {
            if (CPawn* user = m_mountedWeapon->GetUser())
                user->GetStateMachineDriver()->Signal(CStringID(Signal_AimStart));
        } else if (value == 0.0f) {
            if (CPawn* user = m_mountedWeapon->GetUser())
                user->GetStateMachineDriver()->Signal(CStringID(Signal_AimEnd));
        }
    }
}

// 180CFBB80  mountedweaponinputlistener.cpp:136  Turns by the look speed times the frame time, in the weapon's frame. The
// mouse's movement of one frame is taken for a speed too, so how far a count turns depends on the frame rate.
void CMountedWeaponInputListener::UpdateTerminalListener(SContext&, bool preInputDriverUpdate) {
    if (preInputDriverUpdate)
        return;
    float deltaTime = CTimer::GetInstance()->GetFrameGameTime();
    CPawn* user = m_mountedWeapon->GetUser();
    if (!user || !m_mountedWeapon->GetWeapon())
        return;
    float percent =
        m_mountedWeapon ? m_mountedWeapon->GetWeapon()->GetIronsightFOV().m_fovOverrideTransitionPercent : 1.0f;
    float sensitivity = user->GetSkills().m_lookSensitivity;
    float ironSight = user->GetSkills().m_lookSensitivityIronSight;
    if (!CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile()->m_profileSpecificGameConfig->IsGamePadActive()) {
        sensitivity = user->GetSkills().m_lookSensitivityMouse;
        ironSight = user->GetSkills().m_lookSensitivityIronSightMouse;
    }
    sensitivity = (ironSight - sensitivity) * percent + sensitivity;
    m_lookUD = sensitivity * m_lookUDSource;
    m_lookLR = sensitivity * m_lookLRSource;

    CPawnDataContainer& desired = user->GetDesiredData();
    desired.SetLookStickValues(m_lookStickX, m_lookStickY);
    ndAngle3<float> look = desired.m_lookAngles;
    ndAngle3<float> weapon = m_mountedWeapon->GetWeapon()->GetEntity().GetPtr()->GetAngles();
    const ndVec_tpl<float, 3> origin(0.0f, 0.0f, 0.0f);
    Matrix44_tpl<float> a, b;
    a.SetRotationXYZ44(look, origin);
    b.SetRotationZYX44(ndAngle3<float>(-weapon[0].m_value, -weapon[1].m_value, -weapon[2].m_value), origin);
    look.SetFromMatrix(b * a);
    look.SetFromDir(look.ToDir());

    float yaw = deltaTime * m_lookLR, pitch = deltaTime * m_lookUD;
    if (!user->GetSkills().m_zoomFOV.m_aimHelperActivated) {
        yaw *= 180.0f;
        pitch *= 180.0f;
    }
    look[2].m_value = (look[2].m_value * RAD_TO_DEG + yaw) * DEG_TO_RAD;
    look[0].m_value = (look[0].m_value * RAD_TO_DEG + pitch) * DEG_TO_RAD;
    b.SetRotationXYZ44(look, origin);
    a.SetRotationXYZ44(weapon, origin);
    look.SetFromMatrix(a * b);
    desired.m_lookAngles = look;
    desired.m_aimAngles = look;
    float speed = __builtin_fabsf(m_lookLR);
    user->GetSkills().m_lookSpeedSpreadOverride = speed;
}
