#include "code/game/camera/camerathirdcomponent.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"
#include "input/sensitivity.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalExecute,
             "?Execute@CCameraThirdInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CCameraThirdInputListener* self, const CActionValue& actionValue, void* context);

constexpr uint32 Signal_look = 0x2B3AD402;
constexpr uint32 Signal_killcam_look = 0x0FF29F13;

// P0012. 180872D50
// The camera takes the mouse's movement for a speed and multiplies it by the frame time. It is given the speed that turns
// it by what the mouse moved.
void CCameraThirdInputListener::Execute(const CActionValue& actionValue, SContext& context) {
    OriginalExecute(this, actionValue, &context);
    if (!actionValue.m_isMouseInput || (actionValue.m_signal != Signal_look && actionValue.m_signal != Signal_killcam_look))
        return;
    double deltaTime = CTimer::GetInstance()->GetFrameGameTime();
    if (deltaTime <= 0.0)
        return;
    const CInputAxisValue& axis = actionValue.m_axisValue;
    double degrees = GetMouseDegreesPerCount(0.0);
    m_camera->m_yawSpeed = (float)(GetMouseCounts(axis.GetRawAxisValue(0)) * degrees / deltaTime);
    m_camera->m_pitchSpeed = (float)(GetMouseCounts(axis.GetRawAxisValue(1)) * degrees / deltaTime);
}
