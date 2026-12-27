#include "code/core/math/angle3.h"
#include "framepacing/framerate.h"
#include "runtime/enhanced.h"

extern template ndAngle<float> ndAngle<float>::GetShortestDif(const ndAngle&, const ndAngle&);  // the original's

class CPawnDataContainer;

class CPawnBeautifierThirdPlayer {  // partial
protected:
    void SetEffectiveLookAt(float deltaTime, const ndAngle3<float>& angles, CPawnDataContainer& desired,
                            CPawnDataContainer& effective);

    char unk_00[0x110];
    float m_turn;  // our names: -1 to 1, for the animation
    char unk_114[0x148 - 0x114];
    float m_turnTarget;
    char unk_14C[0x180 - 0x14C];
    ndAngle<float> m_lastYaw;
};

FC4_ORIGINAL(void, OriginalSetEffectiveLookAt,
             "?SetEffectiveLookAt@CPawnBeautifierThirdPlayer@@IEAAXMAEBV?$ndAngle3@M@@AEAVCPawnDataContainer@@1@Z",
             CPawnBeautifierThirdPlayer* self, float deltaTime, const ndAngle3<float>& angles, CPawnDataContainer& desired,
             CPawnDataContainer& effective);

// P0165 (B0162). 180B4F1E0
// The original multiplies the turn of the frame by the frame time where it should divide, and smooths by shares of a frame. This
// gives what it does at 30 fps.
void CPawnBeautifierThirdPlayer::SetEffectiveLookAt(float deltaTime, const ndAngle3<float>& angles, CPawnDataContainer& desired,
                                                    CPawnDataContainer& effective) {
    const float target = m_turnTarget, turn = m_turn;
    const ndAngle<float> last = m_lastYaw;
    OriginalSetEffectiveLookAt(this, deltaTime, angles, desired, effective);
    if (deltaTime <= 0.0f)
        return;
    constexpr float AT_30_FPS = 1000.0f / (30.0f * 30.0f);
    const float speed = ndAngle<float>::GetShortestDif(angles[2], last).m_value / deltaTime * AT_30_FPS;
    m_turnTarget = target + (speed - target) * ShareForFrame(0.7, deltaTime);
    const float next = turn + (m_turnTarget - turn) * ShareForFrame(0.1, deltaTime);
    m_turn = next < -1.0f ? -1.0f : next > 1.0f ? 1.0f : next;
}
