#include "code/physics/private/physworldimpl.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalTimeStep, "?TimeStep@CPhysWorldImpl@@QEAAXM@Z", CPhysWorldImpl* self, float timeInterval);

FC4_EXTERN_STATIC(float, g_minTickTime);  // 2.5 ms

// P0032 (B0110). 1804A2710
// The physics moves on by exactly the frame's time, in equal steps as near below 1/60 s as that allows. The original's
// steps come from a fixed series (16.7, 12.5, 9.4, 7.0, 5.3, 4.0, 3.0, 2.2 ms) and leave a rest that changes from frame to
// frame, so everything that moves by physics runs ahead and falls behind, players included. Shorter frames than the
// original's shortest step are gathered as before. A step may be a tenth longer than 1/60 s, so that a frame rate that
// wavers around 60 doesn't switch between one step and two.
void CPhysWorldImpl::TimeStep(float timeInterval) {
    const float fixedStepTime = m_fixedStepTime;
    const float gathered = timeInterval + m_timeStepRest;
    if (timeInterval > 0.0f && gathered >= g_minTickTime) {
        uint32 numSteps = (uint32)(gathered / fixedStepTime + 0.9f);
        numSteps = numSteps ? numSteps : 1;
        if (numSteps <= m_maxStepIterations)
            m_fixedStepTime = gathered / numSteps * 0.999999f;  // under it, so that rounding can't lose a step
    }
    OriginalTimeStep(this, timeInterval);
    m_fixedStepTime = fixedStepTime;
}
