// What the late latch asks of the mouse and of the aiming code (docs/late-latch.md, "The input").
#pragma once
#include "fc4.h"

class CPawn;

struct LatchCounts {
    long long x, y;  // right and down, as the mouse reports them; totals that never go back
};
LatchCounts LatchCountsSoFar();  // everything that has arrived. Any thread, at any time.
LatchCounts LatchCountsTaken();  // of that, what the simulation had taken when this frame read its input. Engine thread.

// How the simulation of this frame turns counts into look angles.
struct LatchTurn {
    float yawPerCount;    // radians for a count to the right, in the engine's sense: positive turns left
    float pitchPerCount;  // radians for a count down: positive turns up
    // How much further the view may turn, each in radians and not below 0.
    float left, right, up, down;
};
// False where the mouse doesn't turn this pawn's view as above: menus and wheels, locked look, a stick or hat in use, cut
// scenes, vehicles and mounted weapons that hold the view. Engine thread, after the pawns' update.
bool LatchTurnPerCount(CPawn& pawn, LatchTurn& turn);

// Keeps a pitch within the limits that the simulation sets. False if there are limits to the yaw as well.
bool LimitLookPitch(CPawn& pawn, float& pitch);
