#include "framepacing/smoothing.h"
#include "runtime/enhanced.h"

class CPawnBeautifierSwim {  // partial
    void UpdateCamera(float deltaTime);

    char unk_00[0x124];
    float m_turnSpeed;  // our name: degrees a second, for the animation
};

FC4_ORIGINAL(void, OriginalUpdateCamera, "?UpdateCamera@CPawnBeautifierSwim@@AEAAXM@Z", CPawnBeautifierSwim* self, float deltaTime);

// P0165 (B0163). 1813C7D70
// The original sets a smoothed speed under 1 to 0. At a high frame rate no step gets past that, so here it is done only
// from above.
void CPawnBeautifierSwim::UpdateCamera(float deltaTime) {
    const float before = m_turnSpeed;
    m_turnSpeed = before + (before < 0.0f ? -1000.0f : 1000.0f);  // so far off that the result isn't taken for 0
    const float from = m_turnSpeed;
    OriginalUpdateCamera(this, deltaTime);
    if (m_turnSpeed == from || deltaTime <= 0.0f) {  // it had nothing to turn
        m_turnSpeed = before;
        return;
    }
    const float target = from + (m_turnSpeed - from) / 0.1f;
    const float speed = before + (target - before) * ShareForFrame(0.1, deltaTime);
    m_turnSpeed = __builtin_fabsf(speed) < 1.0f && __builtin_fabsf(target) < 1.0f ? 0.0f : speed;
}
