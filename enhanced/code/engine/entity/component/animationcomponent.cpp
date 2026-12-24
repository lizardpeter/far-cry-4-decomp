#include "code/engine/entity/component/animationcomponent.h"
#include "framepacing/framerate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateRagdollDriver, "?UpdateRagdollDriver@CAnimationComponent@@AEAAXM@Z",
             CAnimationComponent* self, float deltaTime);

// P0034. 180662000
// The velocity a body has when it becomes a ragdoll is a mean of the last frames, a fifth of it new each frame: of the
// last 150 ms at 30 fps, but of the last 5 ms at 1000, when one jerk of the animation decides how it falls. The original
// still does all the work; only the step it made is changed.
void CAnimationComponent::UpdateRagdollDriver(float deltaTime) {
    const ndVec_tpl<float, 3> before = m_animationVelocity;
    OriginalUpdateRagdollDriver(this, deltaTime);
    if (m_animationVelocity != before)
        m_animationVelocity = before + (m_animationVelocity - before) * (ShareForFrame(0.2, deltaTime) / 0.2f);
}
