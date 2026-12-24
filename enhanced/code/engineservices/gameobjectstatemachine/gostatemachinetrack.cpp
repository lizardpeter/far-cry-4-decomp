#include "code/engineservices/gameobjectstatemachine/gostatemachinetrack.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/pawn.h"
#include "code/game/weapons/triggerstate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CGOStateMachineTrack@@QEAAXPEAVIGOStateContext@@PEAUSGOStateActivationContext@@M@Z",
             CGOStateMachineTrack* self, IGOStateContext* context, SGOStateActivationContext* activationContext, float dtFrame);

const CStringID startshooting = 0x121ADE93;

static bool IsPlayersTriggerDown(const CGOStateMachineTrack* track) {
    if (!g_trigger.driver || g_trigger.frame != CTimer::GetInstance()->GetFrameCounter())
        return false;
    const CWeapon::SWeaponImpl* impl = g_trigger.weapon->m_pImpl;
    if (!impl->m_triggerPressed || impl->m_triggerReleaseRequired || impl->m_timeSinceLastShoot == 0.0f)
        return false;
    for (uint32 i = 0; i < g_trigger.driver->m_trackCount; ++i)
        if (g_trigger.driver->m_tracks[i] == track)
            return true;
    return false;
}

// P0103 (B0215). 1800B3860
// The trigger's signal is given once a frame, before the states move on. A state that has no use for it lets it go, so when
// that state ends in this frame, the one after it hears of the trigger a frame late. Here it is told at once.
void CGOStateMachineTrack::Update(IGOStateContext* context, SGOStateActivationContext* activationContext, float dtFrame) {
    const CGOState* before = m_currentState;
    OriginalUpdate(this, context, activationContext, dtFrame);
    if (m_currentState == before || !m_currentState || !IsPlayersTriggerDown(this))
        return;
    uint32 signals = m_requestedSignalCount;
    Signal(startshooting);
    if (m_requestedSignalCount > signals)
        OriginalUpdate(this, context, activationContext, 0.0f);
}
