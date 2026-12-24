#include "code/crygame/camera/fcxspectatorcamcomponentmp.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"
#include "input/sensitivity.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalExecute,
             "?Execute@CSpectatorInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CSpectatorInputListener* self, const CActionValue& actionValue, void* context);

constexpr uint32 Signal_look = 0x0AFDEBEA;  // what it is the name of isn't known, only that it isn't "look"
constexpr uint32 Signal_killcam_look = 0x0FF29F13;

// What rounding the angles left over.
static struct {
    CFCXSpectatorCamComponentMP* camera;
    double x, y;
} g_rest;

static void Turn(float& angle, double& rest, double by) {
    double exact = (double)angle + rest + by;
    angle = (float)exact;
    rest = exact - (double)angle;
}

// P0116 (B0180). 180DE1380
// The mouse turns the camera by what it moved, here and once. The original leaves the movement for the camera's update,
// which takes it for a speed.
void CSpectatorInputListener::Execute(const CActionValue& actionValue, SContext& context) {
    OriginalExecute(this, actionValue, &context);
    if (!actionValue.m_isMouseInput || (actionValue.m_signal != Signal_look && actionValue.m_signal != Signal_killcam_look))
        return;
    m_camera->m_lookDirectionX = m_camera->m_lookDirectionY = 0.0f;
    const CTimer* timer = CTimer::GetInstance();
    CGamerProfile* profile = CGamerProfileManager::GetInstance()->GetPrimaryGamerProfile();
    if (!profile || !profile->m_profileSpecificGameConfig || timer->IsGamePaused() || timer->IsGamePausedByCheat())
        return;
    if (g_rest.camera != m_camera)
        g_rest = {m_camera, 0.0, 0.0};
    double radians = GetMouseDegreesPerCount(0.0) * RADIANS_PER_DEGREE;
    double x = GetMouseCounts(actionValue.m_axisValue.GetRawAxisValue(0));
    double y = GetMouseCounts(actionValue.m_axisValue.GetRawAxisValue(1));
    if (profile->m_profileSpecificGameConfig->m_mouseInvertY)
        y = -y;
    Turn(m_camera->m_currentXRotation, g_rest.x, -x * radians);
    Turn(m_camera->m_currentYRotation, g_rest.y, y * radians);
}
