#include "latch/latch_input.h"

// A stand-in until the raw input and the aiming code are here: nothing arrives, and no view is the mouse's. Tests set it.
struct LatchInputStandIn {
    LatchCounts soFar, taken;
    LatchTurn turn;
    bool isPlayers;
};
LatchInputStandIn g_latchInputStandIn;

LatchCounts LatchCountsSoFar() { return g_latchInputStandIn.soFar; }

LatchCounts LatchCountsTaken() { return g_latchInputStandIn.taken; }

bool LatchTurnPerCount(CPawn&, LatchTurn& turn) {
    turn = g_latchInputStandIn.turn;
    return g_latchInputStandIn.isPlayers;
}
