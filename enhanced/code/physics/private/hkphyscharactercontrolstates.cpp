#include "runtime/enhanced.h"

class hkpCharacterContext;
struct hkpCharacterOutput;
struct hkpCharacterInput {  // partial
    char unk_00[0x88];
    float m_deltaTime;
};
FC4_OFFSET(hkpCharacterInput, m_deltaTime, 0x88);

class CHkPhysCharacterStateInAir {  // partial
public:
    virtual void update(hkpCharacterContext& context, const hkpCharacterInput& input, hkpCharacterOutput& output);

    char unk_08[8];
    float m_gain;
    float m_airSpeed;
    float m_maxLinearAcceleration;
    char unk_1C[4];
    float m_platformVelocity[4];  // our name: of what the character left, which wears off
};
FC4_OFFSET(CHkPhysCharacterStateInAir, m_gain, 0x10);
FC4_OFFSET(CHkPhysCharacterStateInAir, m_platformVelocity, 0x20);

FC4_ORIGINAL(void, OriginalUpdate,
             "?update@CHkPhysCharacterStateInAir@@UEAAXAEAVhkpCharacterContext@@AEBUhkpCharacterInput@@AEAUhkpCharacterOutput@@@Z",
             CHkPhysCharacterStateInAir* self, hkpCharacterContext& context, const hkpCharacterInput& input,
             hkpCharacterOutput& output);

constexpr float STEP = 1.0f / 60.0f;  // what the values were made for: the original's full step

// Something that gets nearer to its end by `share` of what is left in each of the original's steps falls behind by
// STEP * (1 - share) / share seconds. The share of a step of another length that keeps this.
static float ShareOf(float share, float deltaTime) { return deltaTime / (deltaTime + STEP * (1.0f - share) / share); }

// P0159 (B0257). 1804240B0
// In the air the speed goes 5% of the way to the wanted one in each step of the physics, however short. The original's steps
// are 1/60 s and a rest, ours as long as the frame (P0032). So a jump could be steered four times as well at 240 fps. The height is right at any rate.
void CHkPhysCharacterStateInAir::update(hkpCharacterContext& context, const hkpCharacterInput& input,
                                        hkpCharacterOutput& output) {
    const float deltaTime = input.m_deltaTime, gain = m_gain;
    if (__builtin_fabsf(deltaTime - STEP) < 1e-6f || deltaTime <= 0.0f || gain <= 0.0f)
        return OriginalUpdate(this, context, input, output);
    m_gain = ShareOf(gain, deltaTime);
    const float left = (1.0f - ShareOf(0.25f, deltaTime)) / 0.75f;  // the original leaves 0.75 of it
    for (float& v : m_platformVelocity)
        v *= left;
    OriginalUpdate(this, context, input, output);
    m_gain = gain;
}
