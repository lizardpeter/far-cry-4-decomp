#include "code/game/pawn/equipment/equipmentbase.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/weapons/triggerstate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateBusyTime, "?UpdateBusyTime@CEquipmentBase@@QEAAXXZ", CEquipmentBase* self);

// P0103 (B0215). 180B40F80
// A shot that a press was waiting for comes with the first frame after the weapon was ready. The next one is timed from
// when it was ready, not from that frame, so that the weapon keeps its rate and never beats it.
void CEquipmentBase::UpdateBusyTime() {
    float readyTime = m_busyUntilTime;
    OriginalUpdateBusyTime(this);
    if (g_trigger.weapon != this)
        return;
    const CTimer* timer = CTimer::GetInstance();
    float late = timer->GetGameTime() - readyTime;
    g_trigger.carry = g_trigger.isWaiting && __builtin_fabsf(late) < timer->GetFrameGameTime() ? late : 0.0f;
    m_busyUntilTime -= g_trigger.carry;
}
