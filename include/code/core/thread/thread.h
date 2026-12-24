// Nomad::CThread, and the kinds of task the engine gives Shears.
#pragma once
#include "external/gear/shears/taskpriority.h"
#include "external/gear/thread/thread.h"
#include "fc4_win32.h"

FC4_CRT unsigned int _clearfp();
FC4_CRT unsigned int _controlfp(unsigned int value, unsigned int mask);
void operator delete(void* p) noexcept;

namespace Nomad {
enum TaskType {
    TaskType_EngineTask,
    TaskType_RenderTask,
    TaskType_PhysicTask,
    TaskType_AITask,
    TaskType_EngineMTTask,
    TaskType_RenderJobs,
    TaskType_HPRenderJobs,
    TaskType_EngineJobs,
    TaskType_8,  // new since the Xbox 360 builds, which don't name it: background work
    TaskType_Count
};

class CThread : public Gear::Thread {
public:
    enum EThreadPriority {
        NOMAD_THREAD_PRIORITY_IDLE = -15,
        NOMAD_THREAD_PRIORITY_LOWEST = -2,
        NOMAD_THREAD_PRIORITY_BELOW_NORMAL = -1,
        NOMAD_THREAD_PRIORITY_NORMAL = 0,
        NOMAD_THREAD_PRIORITY_ABOVE_NORMAL = 1,
        NOMAD_THREAD_PRIORITY_HIGHEST = 2,
        NOMAD_THREAD_PRIORITY_TIME_CRITICAL = 15
    };

    static long HwNbCore();
    static uint32 GetCurrentId();
    static void InitPrionities();
    static __forceinline Gear::Shears::TaskPrionity GetPrionityFor(TaskType type) { return ms_prionities[type]; }

    bool Start(long affinity, EThreadPriority priority, uint32 stackSize);
    bool IsStopped() const;
    bool WaitUntilStopped(uint32 milliseconds);  // 0 waits for ever
    void SetPriority(EThreadPriority priority);
    void Pause() override;
    bool Resume(bool force) override;
    int GetAffinityMask() override;
    bool BlockUntilStarted(uint32 milliseconds) override;
    bool BlockUntilStopped(uint32 milliseconds) override;

protected:
    bool InternalStart(bool newStackSize) override;
    int InternalGetAffinity() const override;
    void InternalSetPriority() override;
    void InternalSetPriorityBoost() override;
    bool InternalSetAffinity() override;
    void InternalSetThreadName() override;

    __forceinline static bool IsQuitRequested() { return m_quitRequest; }  // our name

private:
    static bool m_enableFloatExceptions;
    static volatile bool m_quitRequest;
    static long m_nbDetectedCores;  // overrides the number of processors unless it's -1
    static Gear::Shears::TaskPrionity ms_prionities[TaskType_Count];
    static Gear::Shears::GPUSyncMode ms_gpuSyncMode[TaskType_Count];
};
FC4_SIZE(CThread, 0x118);
}  // namespace Nomad
