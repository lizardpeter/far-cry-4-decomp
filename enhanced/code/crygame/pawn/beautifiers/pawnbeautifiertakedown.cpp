#include "code/game/pawn/pawn.h"
#include "framepacing/smoothing.h"
#include "runtime/enhanced.h"

class CPawnBeautifierTakedown {  // partial
protected:
    void UpdatePlayerRotation(float deltaTime);
    void UpdateMovement(float deltaTime);

    char unk_00[0x18];
    CPawn* m_pawn;
    char unk_20[0xC4 - 0x20];
    float m_turn;  // our names. Radians that the frame turns by
    char unk_C8[8];
    float m_turnSpeed;  // for the animation
};
extern template ndAngle<float> ndAngle<float>::GetShortestDif(const ndAngle&, const ndAngle&);  // the original's

FC4_ORIGINAL(void, OriginalUpdatePlayerRotation, "?UpdatePlayerRotation@CPawnBeautifierTakedown@@IEAAXM@Z",
             CPawnBeautifierTakedown* self, float deltaTime);
FC4_ORIGINAL(void, OriginalUpdateMovement, "?UpdateMovement@CPawnBeautifierTakedown@@IEAAXM@Z", CPawnBeautifierTakedown* self,
             float deltaTime);

// P0165 (B0161). 1813C9E80  The animation of turning goes on from here in the next frame.
void CPawnBeautifierTakedown::UpdateMovement(float deltaTime) {
    const float before = m_turnSpeed;
    OriginalUpdateMovement(this, deltaTime);
    if (deltaTime > 0.0f)
        m_turnSpeed = SmoothForFrame(before, m_turnSpeed, 0.075, deltaTime);
}

// P0165 (B0161). 1813D2640  Another player's takedown turns by a fifth of what is left; one's own is timed already.
void CPawnBeautifierTakedown::UpdatePlayerRotation(float deltaTime) {
    const float left = ndAngle<float>::GetShortestDif(m_pawn->GetEffectiveData().m_lookAngles[2],
                                                      m_pawn->GetDesiredData().m_lookAngles[2]).m_value;
    OriginalUpdatePlayerRotation(this, deltaTime);
    if (left != 0.0f && __builtin_fabsf(m_turn - 0.2f * left) < 1e-5f)
        m_turn = left * ShareForFrame(0.2, deltaTime);
}
