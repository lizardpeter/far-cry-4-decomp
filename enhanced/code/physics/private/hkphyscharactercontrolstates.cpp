#include "input/jump_time.h"
#include "runtime/enhanced.h"

class hkpCharacterContext;
struct hkpCharacterOutput {  // partial
    float m_velocity[4];
    float m_inputVelocity[4];  // the context limits what a step may change this by (1804240B0's caller, 181ED99D0)
};
struct hkpCharacterInput {  // partial
    char unk_00[0x10];
    float m_up[4];
    char unk_20[0x88 - 0x20];
    float m_deltaTime;
};
FC4_OFFSET(hkpCharacterInput, m_deltaTime, 0x88);

class CHkPhysCharacterStateInAir {  // partial
public:
    virtual void update(hkpCharacterContext& context, const hkpCharacterInput& input, hkpCharacterOutput& output);
    void UpdateForStep(hkpCharacterContext& context, const hkpCharacterInput& input, hkpCharacterOutput& output);  // ours

    char unk_08[8];
    float m_gain;
    float m_airSpeed;
    float m_maxLinearAcceleration;
    char unk_1C[4];
    float m_platformVelocity[4];  // our name: of what the character left, which wears off
    float m_riseMean;  // our names: the speed upwards that the last step went with
    float m_rise;      // and that it ended with
};
FC4_OFFSET(CHkPhysCharacterStateInAir, m_gain, 0x10);
FC4_OFFSET(CHkPhysCharacterStateInAir, m_platformVelocity, 0x20);

FC4_ORIGINAL(void, OriginalUpdate,
             "?update@CHkPhysCharacterStateInAir@@UEAAXAEAVhkpCharacterContext@@AEBUhkpCharacterInput@@AEAUhkpCharacterOutput@@@Z",
             CHkPhysCharacterStateInAir* self, hkpCharacterContext& context, const hkpCharacterInput& input,
             hkpCharacterOutput& output);

JumpTime g_jumpTime;
JumpWait g_jumpWait;

// The context limits what a step changes this speed by, and would cut the leap like a collision.
static void AllowRise(float mean, const hkpCharacterInput& input, hkpCharacterOutput& output) {
    float* was = output.m_inputVelocity;
    const float* up = input.m_up;
    const float rise = was[0] * up[0] + was[1] * up[1] + was[2] * up[2];
    for (int i = 0; i < 4; ++i)
        was[i] += (mean - rise) * up[i];
}

// P0162. The jump has had this whole step; now it gets only the part after the press.
static void Wait(CHkPhysCharacterStateInAir& state, const hkpCharacterInput& input, hkpCharacterOutput& output) {
    const float step = input.m_deltaTime, waits = g_jumpWait.seconds < step ? g_jumpWait.seconds : step;
    g_jumpWait.seconds -= step;
    const float start = 2.0f * state.m_riseMean - state.m_rise, gravity = (start - state.m_rise) / step, rises = step - waits;
    // Not nothing: the state takes a character that doesn't rise for one that has landed.
    float mean = (start - 0.5f * gravity * rises) * rises / step;
    mean = mean > 0.002f ? mean : 0.002f;
    for (int i = 0; i < 4; ++i)
        output.m_velocity[i] += (mean - state.m_riseMean) * input.m_up[i];
    state.m_riseMean = mean;
    state.m_rise = start - gravity * rises;
}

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
        OriginalUpdate(this, context, input, output);
    else
        UpdateForStep(context, input, output);
    if (g_jumpWait.state != this || deltaTime <= 0.0f)
        return;
    if (g_jumpWait.seconds > 0.0f)
        Wait(*this, input, output);
    else
        g_jumpWait.state = nullptr;  // the first whole step, which goes from the part to the full speed
    AllowRise(m_riseMean, input, output);
}

void CHkPhysCharacterStateInAir::UpdateForStep(hkpCharacterContext& context, const hkpCharacterInput& input,
                                               hkpCharacterOutput& output) {
    const float deltaTime = input.m_deltaTime, gain = m_gain;
    m_gain = ShareOf(gain, deltaTime);
    const float left = (1.0f - ShareOf(0.25f, deltaTime)) / 0.75f;  // the original leaves 0.75 of it
    for (float& v : m_platformVelocity)
        v *= left;
    OriginalUpdate(this, context, input, output);
    m_gain = gain;
}
