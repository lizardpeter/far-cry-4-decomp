#include "code/game/weapons/mountedweaponinputlistener.h"
#include "code/core/math/matrix.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/weapons/mountedweapon.h"
#include "input/sensitivity.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalExecute,
             "?Execute@CMountedWeaponInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CMountedWeaponInputListener* self, const CActionValue& actionValue, void* context);
constexpr float DEG_TO_RAD = 0.017453292519943295f;
constexpr float RAD_TO_DEG = 180.0f / ndAngle<float>::PI;
constexpr uint32 Signal_look_mw = 0xA64F4C06;

// Degrees, left and up, that no frame has turned the weapon by yet.
static struct {
    CMountedWeaponInputListener* listener;  // null if the stick moved last
    double yaw, pitch;
    double localYaw, localPitch;  // radians: where it last pointed, seen from the weapon's entity
} g_mouse;

// The look angles go to the weapon's frame and back in floats every frame, and at one count a frame that rounding adds up
// to a thousandth of the turn. When the angle came back to where it was but for rounding, go on from the exact one.
static void Turn(ndAngle<float>& angle, double& exact, double by) {
    constexpr double PI = 3.1415926535897932, ROUNDING = 2e-6;
    double away = (double)angle.m_value - exact;
    away -= 2.0 * PI * (double)(long long)(away / (2.0 * PI) + (away < 0.0 ? -0.5 : 0.5));
    exact = (double)angle.m_value - (away < ROUNDING && away > -ROUNDING ? away : 0.0) + by;
    angle.m_value = (float)exact;
}

// P0011. 180CE9F70
void CMountedWeaponInputListener::Execute(const CActionValue& actionValue, SContext& context) {
    OriginalExecute(this, actionValue, &context);
    if (actionValue.m_signal != Signal_look_mw || !context.unk_8)
        return;
    const CTimer* timer = CTimer::GetInstance();
    CPawn* user = actionValue.m_isMouseInput ? m_mountedWeapon->GetUser() : nullptr;
    if (!user || user->GetSkills().m_zoomFOV.m_aimHelperActivated ||
        timer->IsGamePaused() || timer->IsGamePausedByCheat()) {
        g_mouse = {};
        return;
    }
    if (g_mouse.listener != this) {
        g_mouse = {};
        g_mouse.listener = this;
    }
    const CInputAxisValue& axis = actionValue.m_axisValue;
    double x = GetMouseCounts(axis.GetRawAxisValue(0));
    double y = GetMouseCounts(axis.GetRawAxisValue(1));
    CGamerProfile* profile = CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile();
    if (profile->m_profileSpecificGameConfig->m_mouseInvertY)
        y = -y;
    CWeapon* weapon = m_mountedWeapon->GetWeapon();
    double degrees = GetMouseDegreesPerCount(weapon ? GetAimDownSightsShare(weapon) : 0.0);
    g_mouse.yaw -= x * degrees;
    g_mouse.pitch += y * degrees;
}

// P0011. 180CFBB80
// The original takes the mouse's movement for a speed and multiplies it by the frame time. Here it is the turn itself, once.
// The rest is as in src/: the function can't be wrapped, because its first bytes hold a jump.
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

    if (g_mouse.listener == this) {
        Turn(look[2], g_mouse.localYaw, g_mouse.yaw * RADIANS_PER_DEGREE);
        Turn(look[0], g_mouse.localPitch, g_mouse.pitch * RADIANS_PER_DEGREE);
        g_mouse.yaw = g_mouse.pitch = 0.0;
    } else {
        float yaw = deltaTime * m_lookLR, pitch = deltaTime * m_lookUD;
        if (!user->GetSkills().m_zoomFOV.m_aimHelperActivated) {
            yaw *= 180.0f;
            pitch *= 180.0f;
        }
        look[2].m_value = (look[2].m_value * RAD_TO_DEG + yaw) * DEG_TO_RAD;
        look[0].m_value = (look[0].m_value * RAD_TO_DEG + pitch) * DEG_TO_RAD;
    }
    b.SetRotationXYZ44(look, origin);
    a.SetRotationXYZ44(weapon, origin);
    look.SetFromMatrix(a * b);
    desired.m_lookAngles = look;
    desired.m_aimAngles = look;
    float speed = __builtin_fabsf(m_lookLR);
    user->GetSkills().m_lookSpeedSpreadOverride = speed;
}
