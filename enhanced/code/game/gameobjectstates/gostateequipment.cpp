#include "code/game/gameobjectstates/gostateequipment.h"
#include "code/game/weapons/triggerstate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(float, OriginalGetDuration, "?GetDuration@CGOStateEquipment@@AEBAMPEAVCEquipmentBase@@PEAVCPawn@@@Z",
             const CGOStateEquipment* self, CEquipmentBase* equipment, CPawn* pawn);

// P0103 (B0215). 180A8CB80  The state of a shot ends when the weapon is ready again (UpdateBusyTime, just before).
float CGOStateEquipment::GetDuration(CEquipmentBase* equipment, CPawn* pawn) const {
    float duration = OriginalGetDuration(this, equipment, pawn);
    if (m_durationPolicy == 0 && equipment && equipment == g_trigger.weapon && duration > 2.0f * g_trigger.carry)
        duration -= g_trigger.carry;
    return duration;
}
