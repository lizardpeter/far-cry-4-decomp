#include "code/game/weapons/weapon.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/pawn.h"
#include "code/game/weapons/triggerstate.h"
#include "input/shot_view.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateTrigger, "?UpdateTrigger@SWeaponImpl@CWeapon@@QEAAXPEAVCPawn@@M@Z", CWeapon::SWeaponImpl* self,
             CPawn* user, float triggerValue);

TriggerState g_trigger;
constexpr float LONGEST_WAIT = 1.0f;  // seconds from the press

// P0103 (B0215). 180D27DA0
// With a weapon that isn't automatic, a press while the last shot's cycle still runs is kept: the trigger stays down for the
// game until the shot has come. The original forgets the press if it is over before the weapon is ready.
void CWeapon::SWeaponImpl::UpdateTrigger(CPawn* user, float triggerValue) {
    const CTimer* timer = CTimer::GetInstance();
    float now = timer->GetGameTime();
    if (g_trigger.weapon != m_weapon)
        g_trigger = {};
    g_trigger.weapon = m_weapon;
    g_trigger.driver = user->GetStateMachineDriver();
    g_trigger.frame = timer->GetFrameCounter();

    bool isDown = triggerValue > m_commonWeaponProperties->m_fireTriggerPressThreshold;
    if (g_trigger.isWaiting && m_triggerReleaseRequired) {  // the shot has come
        g_trigger.isWaiting = false;
        if (g_trigger.wasReleased && isDown)  // for another press already
            OriginalUpdateTrigger(this, user, 0.0f);
    }
    bool isBusy = m_weapon->IsSingleShot() && m_commonWeaponProperties->m_controlsSpeedOfShootAnims && m_ammoInClip > 0 &&
                  (now < m_weapon->m_busyUntilTime || m_weapon->NeedsPrepare());
    if (isBusy) {
        g_trigger.lastBusyTime = now;
        if (isDown && !m_triggerReleaseRequired && !g_trigger.isWaiting) {
            g_trigger.isWaiting = true;
            g_trigger.wasReleased = false;
            g_trigger.pressTime = now;
        }
    }
    // Then something else keeps it from shooting, a reload for one. A weapon that is worked by hand between two shots
    // counts as prepared before that is over.
    bool isByHand = m_commonWeaponProperties->GetFireRateMode() == STR_PrepareShot;
    if ((now - g_trigger.lastBusyTime > 2.0f * timer->GetFrameGameTime() + 0.02f && !isByHand) ||
        now - g_trigger.pressTime > LONGEST_WAIT)
        g_trigger.isWaiting = false;
    if (g_trigger.isWaiting && !isDown) {
        g_trigger.wasReleased = true;
        triggerValue = 1.0f;
    }

    bool wasPressed = m_triggerPressed;
    OriginalUpdateTrigger(this, user, triggerValue);
    if (!wasPressed && m_triggerPressed)
        NoteTriggerPress();  // P0102
}
