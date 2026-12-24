// P0103: a press of the trigger that waits for the weapon, shared by the functions that see to it.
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
};
extern TriggerState g_trigger;
