#include "input/jump_time.h"
#include "runtime/enhanced.h"

struct SPhysCharacterControllerEntityMoveInput {  // partial
    float m_velocity[3];
    char unk_0C[0x18 - 0xC];
    bool m_jump;
};
FC4_OFFSET(SPhysCharacterControllerEntityMoveInput, m_jump, 0x18);

class CPhysRigidCharacterControllerEntityImpl {  // partial
public:
    virtual void SetMoveInput(const SPhysCharacterControllerEntityMoveInput& input);

    char unk_08[0xC0 - 8];
    CHkPhysCharacterStateInAir* m_stateInAir;
};
FC4_OFFSET(CPhysRigidCharacterControllerEntityImpl, m_stateInAir, 0xC0);

FC4_ORIGINAL(void, OriginalSetMoveInput,
             "?SetMoveInput@CPhysRigidCharacterControllerEntityImpl@@UEAAXAEBUSPhysCharacterControllerEntityMoveInput@@@Z",
             CPhysRigidCharacterControllerEntityImpl* self, const SPhysCharacterControllerEntityMoveInput& input);

// P0162. 1804851C0  CPawn::UpdateMovement has made g_jumpTime its own if the jump is the player's.
void CPhysRigidCharacterControllerEntityImpl::SetMoveInput(const SPhysCharacterControllerEntityMoveInput& input) {
    OriginalSetMoveInput(this, input);
    if (g_jumpWait.state == m_stateInAir)
        g_jumpWait.state = nullptr;  // what was left of another frame's
    if (input.m_jump && g_isJumpersMove)
        g_jumpWait = {m_stateInAir, g_jumpTime.seconds};
}
