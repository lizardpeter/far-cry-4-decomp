// The time step of code/physics/private/physworldimpl.cpp. The rest isn't here yet.
#include "code/physics/private/physworldimpl.h"

FC4_STATIC(float, g_minTickTime) = 0.0025f;

// inlined. As many steps as fit in the time gathered, 1/60 s each. When there is less than that the step is made
// shorter, by a quarter at a time, down to g_minTickTime; so its length follows the frame rate.
__forceinline bool CPhysWorldImpl::ComputeStepTime(float deltaTime, uint32& numSteps, float& stepTime) {
    numSteps = 0;
    if (deltaTime == 0.0f)
        return false;
    m_timeStepRest = deltaTime + m_timeStepRest;
    if (m_timeStepRest < g_minTickTime)
        return false;
    stepTime = m_fixedStepTime;
    while (m_timeStepRest < stepTime && stepTime > g_minTickTime)
        stepTime *= 0.75f;
    if (!(stepTime > m_lastStepTime * 0.25f))
        return false;
    numSteps = (uint32)(long long)(m_timeStepRest / stepTime);
    if (numSteps > m_maxStepIterations)
        numSteps = m_maxStepIterations;
    m_timeStepRest -= numSteps * stepTime;
    if (m_timeStepRest < 0.0f)
        m_timeStepRest = 0.0f;
    return true;
}

// 1804A2710  code/physics/private/physworldimpl.cpp:1429
void CPhysWorldImpl::TimeStep(float timeInterval) {
    const unsigned int kFlushToZero = 0x8000;
    const unsigned short oldFlushToZero = __builtin_ia32_stmxcsr() & kFlushToZero;
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | kFlushToZero);

    PerformDelayedChecks();
    m_totalPhysDeltaTime = 0.0f;
    uint32 numSteps;
    float stepTime;
    if (ComputeStepTime(timeInterval, numSteps, stepTime)) {
        m_totalPhysDeltaTime = numSteps * stepTime;
        PreTimeStep(m_totalPhysDeltaTime, stepTime);
        m_hkWorld->m_simulation->m_currentTime = m_hkWorld->m_simulation->m_currentPsiTime;
        m_hkHeightFieldShape->m_impassCheck = true;
        m_hkHeightFieldShapeLowRes->m_impassCheck = true;
        for (CPhysRagdollEntityImpl **it = m_ragdolls.Begin(), **end = m_ragdolls.End(); it != end; ++it)
            (*it)->TimeStep(m_totalPhysDeltaTime);

        PreIteration(m_totalPhysDeltaTime);
        for (uint64 i = numSteps; i != 0; --i)
            IterateOnce(stepTime);

        m_hkWorld->m_simulation->m_currentTime += m_timeStepRest;
        m_hkHeightFieldShape->m_impassCheck = false;
        m_hkHeightFieldShapeLowRes->m_impassCheck = false;
        const int numThreads = m_maxAllowedThreads < m_numWantedThreads ? m_maxAllowedThreads : m_numWantedThreads;
        if (m_jobThreadPool && numThreads != m_jobThreadPool->getNumThreads())
            m_jobThreadPool->setNumThreads(numThreads);
        PostTimeStep(m_totalPhysDeltaTime);
    }
    m_iterationCount = numSteps;
    PostIteration(m_totalPhysDeltaTime);

    __builtin_ia32_ldmxcsr((__builtin_ia32_stmxcsr() & ~kFlushToZero) | oldFlushToZero);
}
