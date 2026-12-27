// P0162. When in a frame the player jumped.
//
// The physics goes through the time of the whole frame with the jump from its start. So a jump that a key began later in
// the frame has to wait on the ground for the time before: CPawnInputListener::ProcessJump notes it, the controller is
// found when the pawn hands it the jump (CPawn::UpdateMovement), and its state in the air waits.
#pragma once

class CPawn;
class CHkPhysCharacterStateInAir;

struct JumpTime {
    const CPawn* pawn;
    unsigned int frame;
    float seconds;  // from the start of the frame to the press, in game time
};
extern JumpTime g_jumpTime;

extern bool g_isJumpersMove;  // while the jumping pawn hands its movement to its controller

struct JumpWait {
    const CHkPhysCharacterStateInAir* state;
    float seconds;  // left
};
extern JumpWait g_jumpWait;
