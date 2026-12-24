#include "code/game/weapons/weaponfirerepairstrategy.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CWeaponFireRepairStrategy@@UEAAXM@Z", CWeaponFireRepairStrategy* self, float deltaTime);

// What a timer that ran out in this frame is set to: the time that it ran over counts for the next interval. Not after a
// timer of 0, which is one that starts now, and never more than one interval, so that a long frame isn't made up for.
static float Restart(float before, float after, float deltaTime) {
    float left = before - deltaTime;
    if (before <= 0.0f || left >= 0.0f)
        return after;
    return after + left > 0.0f ? after + left : 0.0f;
}

// P0101. 180D82520
// The tool repairs every 0.1 s, and the original counts each 0.1 s from the frame that the last one ended in.
void CWeaponFireRepairStrategy::Update(float deltaTime) {
    bool isInUse = m_isReady && m_isInUse && m_weapon->GetWielder();
    float repair = m_timeToNextRepair, stim = m_timeToNextStim;
    OriginalUpdate(this, deltaTime);
    if (isInUse && m_isInUse) {
        m_timeToNextRepair = Restart(repair, m_timeToNextRepair, deltaTime);
        m_timeToNextStim = Restart(stim, m_timeToNextStim, deltaTime);
    }
}
