#include "code/game/vehicles/vehicleinputlistener.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/beautifiers/pawnbeautifierridableentity.h"
#include "input/sensitivity.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalExecute,
             "?Execute@CVehicleInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CVehicleInputListener* self, const CActionValue& actionValue, void* context);
FC4_ORIGINAL(void, OriginalComputeCamLookAngles,
             "?ComputeCamLookAngles@CPawnBeautifierRidableEntity@@IEAAXMPEAVCPhysComponent@@AEAV?$ndAngle3@M@@@Z",
             CPawnBeautifierRidableEntity* self, float deltaTime, CPhysComponent* physComponent, ndAngle3<float>& lookAngles);

constexpr uint32 Signal_mouse_look = 0x957D316C;

// Counts to the right and up that no frame has turned the view in a vehicle by yet.
static struct {
    double x, y;
} g_mouse;

// P0115. 180C97040
// The signal is only for a view of the vehicle that has a mouse look of its own. In the shipped input map `look` turns the
// view in vehicles as on foot (P0010), and nothing sends this one.
void CVehicleInputListener::Execute(const CActionValue& actionValue, SContext& context) {
    OriginalExecute(this, actionValue, &context);
    if (actionValue.m_signal != Signal_mouse_look)
        return;
    const CTimer* timer = CTimer::GetInstance();
    if (!actionValue.m_isMouseInput || !context.unk_8 || timer->IsGamePaused() || timer->IsGamePausedByCheat()) {
        g_mouse = {};
        return;
    }
    const CInputAxisValue& axis = actionValue.m_axisValue;
    CGamerProfile* profile = CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile();
    double y = GetMouseCounts(axis.GetRawAxisValue(1));
    g_mouse.x += GetMouseCounts(axis.GetRawAxisValue(0));
    g_mouse.y += profile->m_profileSpecificGameConfig->m_mouseInvertY ? -y : y;
}

// P0115. 180B56980
// The original takes the mouse's movement for a speed. Here the view turns by it once, whatever the frame time is. That the
// listener left a value in the beautifier says that the movement was for this view.
void CPawnBeautifierRidableEntity::ComputeCamLookAngles(float deltaTime, CPhysComponent* physComponent,
                                                        ndAngle3<float>& lookAngles) {
    bool isMouse = (m_mouseLookX != 0.0f || m_mouseLookY != 0.0f) && (g_mouse.x != 0.0 || g_mouse.y != 0.0);
    if (isMouse)
        m_mouseLookX = m_mouseLookY = 0.0f;
    OriginalComputeCamLookAngles(this, deltaTime, physComponent, lookAngles);
    if (!isMouse)
        return;
    double radians = GetMouseDegreesPerCount(GetAimDownSightsShare(m_pawn)) * RADIANS_PER_DEGREE;
    lookAngles[2].m_value = (float)((double)lookAngles[2].m_value - g_mouse.x * radians);
    lookAngles[0].m_value = (float)((double)lookAngles[0].m_value + g_mouse.y * radians);
    g_mouse = {};
}
