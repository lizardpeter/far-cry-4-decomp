#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/pawn.h"
#include "code/game/weapons/triggerstate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CGOStateMachineDriver@@QEAAXM@Z", CGOStateMachineDriver* self, float dtFrame);

// A state that follows itself does so once in an update, so an automatic weapon shoots no more often than there are updates.
static void Advance(CGOStateMachineDriver* driver, float time) {
    constexpr float LONGEST = 1.0f / 30.0f;  // shorter than any weapon's cycle
    const int updates = g_trigger.isAutomatic && g_trigger.weapon->m_pImpl->m_triggerPressed ? (int)(time / LONGEST) + 1 : 1;
    for (int i = 0; i < updates; ++i)
        OriginalUpdate(driver, time / (float)updates);
}

// P0160 (B0258). 1800B5CB0
// The player's states, in the frame in which the trigger of an automatic weapon went down or up: up to that moment first, then
// the rest. So the shots of a burst come at the weapon's intervals from the press, not from the frame that saw it, and all
// that were due before the release still come, and none after it. The states hear of a press at the end of an update, so
// it has been signalled by then.
void CGOStateMachineDriver::Update(float dtFrame) {
    if (this != g_trigger.driver || g_trigger.frame != CTimer::GetInstance()->GetFrameCounter())
        return OriginalUpdate(this, dtFrame);
    const float press = g_trigger.pressShare, release = g_trigger.releaseShare;
    g_trigger.pressShare = TriggerState::NEVER;
    float done = 0.0f;
    if (press >= 0.0f)
        Advance(this, done = dtFrame * press);
    if (release >= 0.0f) {
        const float until = dtFrame * release;
        Advance(this, until - done);
        done = until;
        ReleaseTrigger();
    }
    Advance(this, dtFrame - done);
}
