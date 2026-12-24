// CPhysWorldImpl: the Havok side of CPhysWorld. Declared as far as the time step needs it.
#pragma once
#include "code/core/containers/vector.h"

class CPhysWorld;
class CPhysRagdollEntityImpl {
public:
    void TimeStep(float deltaTime);
};

// Havok's, only the members used here
class hkpSimulation {
public:
    unsigned char unk_00[0x24];
    float m_currentTime;
    float m_currentPsiTime;  // the time the last step ended at
};
class hkpWorld {
public:
    unsigned char unk_00[0x10];
    hkpSimulation* m_simulation;
};
class hkJobThreadPool {
public:
    virtual void unk_00();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual void unk_28();
    virtual int getNumThreads() const;
    virtual void setNumThreads(int numThreads);
};
class hkpNomadHeightFieldShape {
public:
    unsigned char unk_00[0xB4];
    bool m_impassCheck;
};

class CPhysWorldImpl {
public:
    virtual ~CPhysWorldImpl();
    void TimeStep(float timeInterval);
    __forceinline float GetTotalPhysDeltaTime() const { return m_totalPhysDeltaTime; }
    __forceinline float GetTimeStepRest() const { return m_timeStepRest; }
    __forceinline float GetFixedStepTime() const { return m_fixedStepTime; }

protected:
    void PerformDelayedChecks();
    void PreTimeStep(float timeInterval, float stepTime);
    void PreIteration(float deltaTime);
    void IterateOnce(float stepTime);
    void PostTimeStep(float timeInterval);
    void PostIteration(float deltaTime);

private:
    __forceinline bool ComputeStepTime(float deltaTime, uint32& numSteps, float& stepTime);

    friend struct CPhysWorldImplLayout;
    void* m_physThreadCallback;
    float m_lastStepTime;  // -1 from the constructor on: nothing sets it
    hkpWorld* m_hkWorld;
    unsigned char unk_020[0x40];
    hkJobThreadPool* m_jobThreadPool;
    unsigned char unk_068[0x138];
    ndVector<CPhysRagdollEntityImpl*> m_ragdolls;
    unsigned char unk_1B0[0x30];
    hkpNomadHeightFieldShape* m_hkHeightFieldShape;
    void* m_heightFieldEntityLowRes;
    hkpNomadHeightFieldShape* m_hkHeightFieldShapeLowRes;
    CPhysWorld* m_world;
    unsigned char unk_200[0xC];
    float m_timeStepRest;
    float m_fixedStepTime;
    float m_totalPhysDeltaTime;  // simulated in the last TimeStep
    uint32 m_maxStepIterations;
    int m_numWantedThreads;
    int m_maxAllowedThreads;
    uint32 m_iterationCount;
};
struct CPhysWorldImplLayout {
    FC4_OFFSET(CPhysWorldImpl, m_lastStepTime, 0x10);
    FC4_OFFSET(CPhysWorldImpl, m_jobThreadPool, 0x60);
    FC4_OFFSET(CPhysWorldImpl, m_ragdolls, 0x1A0);
    FC4_OFFSET(CPhysWorldImpl, m_hkHeightFieldShapeLowRes, 0x1F0);
    FC4_OFFSET(CPhysWorldImpl, m_timeStepRest, 0x20C);
    FC4_OFFSET(CPhysWorldImpl, m_iterationCount, 0x224);
};
