#include "code/game/pawn/pawn.h"
#include "code/engineservices/timer/timer.h"
#include "input/jump_time.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateMovement, "?UpdateMovement@CPawn@@QEAAXAEBV?$ndVec_tpl@M$02@@AEBV?$ndAngle@M@@_N2@Z", CPawn* self,
             const ndVec_tpl<float, 3>& speed, const ndAngle<float>& yaw, bool a, bool b);

bool g_isJumpersMove;

// P0162. 180C208D0
void CPawn::UpdateMovement(const ndVec_tpl<float, 3>& speed, const ndAngle<float>& yaw, bool a, bool b) {
    g_isJumpersMove = g_jumpTime.pawn == this && g_jumpTime.frame == CTimer::GetInstance()->GetFrameCounter();
    OriginalUpdateMovement(this, speed, yaw, a, b);
    g_isJumpersMove = false;
}
