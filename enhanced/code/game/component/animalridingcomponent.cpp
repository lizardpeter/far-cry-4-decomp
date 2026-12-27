#include "framepacing/smoothing.h"
#include "runtime/enhanced.h"

class CAnimalRidingComponent {  // partial
    void UpdateSwimmingDepth(float deltaTime);

    char unk_00[0x3D0];
    float m_swimmingSpeed;  // our name: up and down
};

FC4_ORIGINAL(void, OriginalUpdateSwimmingDepth, "?UpdateSwimmingDepth@CAnimalRidingComponent@@AEAAXM@Z",
             CAnimalRidingComponent* self, float deltaTime);

// P0165 (B0164). 180884200
void CAnimalRidingComponent::UpdateSwimmingDepth(float deltaTime) {
    const float before = m_swimmingSpeed;
    OriginalUpdateSwimmingDepth(this, deltaTime);
    if (m_swimmingSpeed != 0.0f && deltaTime > 0.0f)  // 0: it doesn't swim
        m_swimmingSpeed = SmoothForFrame(before, m_swimmingSpeed, 0.1, deltaTime);
}
