#include "code/game/gameobjectstates/gostateequipment.h"
#include "code/engineservices/gameobjectstatemachine/gostatemachinetrack.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/pawn.h"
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

// P0161 (B0260). 180A82360
// The state of a shot is paused until its animation has started, which is after all states had their time in the frame. So each
// shot lost what was left of its frame, and the weapon's rate depended on the frame rate. For the player's weapon the cycle
// begins with the shot; the animation follows as before.
void CGOStateEquipment::Update(IGOStateContext* context, float dtFrame) {
    if (m_isPaused && m_durationPolicy == 0 && g_trigger.driver &&
        g_trigger.frame == CTimer::GetInstance()->GetFrameCounter())
        for (uint32 i = 0; i < g_trigger.driver->m_trackCount; ++i)
            if (g_trigger.driver->m_tracks[i]->m_currentState == this)
                m_isPaused = false;
    CGOStateAnim::Update(context, dtFrame);
}
