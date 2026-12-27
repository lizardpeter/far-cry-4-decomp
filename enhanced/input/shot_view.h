// Where a player's shot goes: along the view at the moment of the press, not that of the last picture (docs/weapons.md).
#pragma once
#include "fc4.h"

class CPawn;

void NoteTriggerPress();

// P0160. When in this frame the key or button that shoots went down or up. False if it isn't known: a stick's trigger, or a
// click that was over before the last frame saw it.
bool GetTriggerShare(bool isDown, float& share);  // the trigger has gone down in this frame

// From the camera of the last frame, which the original shoots along, to the view that the shot is for. In the frame of a
// press that is where the mouse was at the press; for later shots it is the view after this frame's look. False if this
// frame's look didn't turn the pawn's view, or its limits aren't known.
struct ShotTurn {
    float yaw, pitch;  // radians, left and up
};
bool GetShotTurn(CPawn& pawn, ShotTurn& turn);
