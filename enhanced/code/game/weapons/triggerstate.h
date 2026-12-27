// P0103: a press of the trigger that waits for the weapon. P0160: when in a frame it went down or up. Shared by the functions that see to it.
#pragma once
#include "code/game/weapons/weapon.h"

class CGOStateMachineDriver;

struct TriggerState {
    CWeapon* weapon;  // the player's, as the next: from SWeaponImpl::UpdateTrigger
    CGOStateMachineDriver* driver;
    unsigned int frame;     // of the last update
    bool isWaiting;         // for a weapon that isn't automatic: the press came before the weapon was ready
    bool wasReleased;       // since
    float pressTime;        // of the press that waits
    float lastBusyTime;     // when the weapon wasn't ready yet
    float carry;            // how much later than it could have the waiting shot came, taken off the next one's wait

    // P0160, for a weapon that is automatic. Shares of the frame (enhanced/input/moments.h), or NEVER.
    static constexpr float NEVER = -1.0f;
    float pressShare = NEVER;
    float releaseShare = NEVER;  // the weapon hasn't been told yet
    CPawn* user = nullptr;
    bool isAutomatic = false;
};
extern TriggerState g_trigger;
void ReleaseTrigger();  // P0160
