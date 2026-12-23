#include "code/core/thread/thread.h"
#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/system/platform.h"
#include "external/gear/system/system.h"

namespace Nomad {
using namespace Gear::Shears;

bool CThread::m_enableFloatExceptions;
volatile bool CThread::m_quitRequest;
long CThread::m_nbDetectedCores = -1;
TaskPrionity CThread::ms_prionities[TaskType_Count];
GPUSyncMode CThread::ms_gpuSyncMode[TaskType_Count];

// 180001F80  code/core/thread/thread.h
bool CThread::Start(long affinity, EThreadPriority priority, uint32 stackSize) {
    if (m_enableFloatExceptions) {
        _clearfp();
        _controlfp(0, 0x1C);  // _EM_ZERODIVIDE | _EM_OVERFLOW | _EM_INVALID, of the starting thread
    }
    if (affinity == -1) {
        uint64 processMask, systemMask;
        GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask);
        affinity = (long)processMask;  // the first 32 processors
    }
    return StartThread(priority, stackSize, affinity);
}

// 18004C690  code/core/thread/thread.cpp
int CThread::GetAffinityMask() { return ~(~0u << Gear::Platform::GetRef().m_logicalProcessorCount); }

// 18004C6F0  code/core/thread/thread.cpp
bool CThread::BlockUntilStarted(uint32 milliseconds) { return m_StartEvent.WaitWithTimeout(milliseconds); }

// 18004C630  code/core/thread/thread.cpp:27
long CThread::HwNbCore() {
    long count = Gear::Platform::GetRef().m_logicalProcessorCount;
    return m_nbDetectedCores != -1 ? m_nbDetectedCores : count;
}

// 180B5E520  code/core/thread/thread.cpp:57
bool CThread::IsStopped() const { return const_cast<CThread*>(this)->BlockUntilStopped(0); }

// 18005FA10  code/core/thread/thread.cpp:62
void CThread::SetPriority(EThreadPriority priority) { Gear::Thread::SetPriority(priority); }

// 18004C670  code/core/thread/thread.cpp:68
void CThread::Pause() { Gear::Thread::Pause(); }

// 18004C680  code/core/thread/thread.cpp:73
bool CThread::Resume(bool force) { return Gear::Thread::Resume(force); }

// 18004C6D0  code/core/thread/thread.cpp:83
bool CThread::WaitUntilStopped(uint32 milliseconds) { return BlockUntilStopped(milliseconds ? milliseconds : kInfinite); }

// 18004C700  code/core/thread/thread.cpp:94
bool CThread::BlockUntilStopped(uint32 milliseconds) { return Gear::Thread::BlockUntilStopped(milliseconds); }

// 18004C710  code/core/thread/thread.cpp:99
uint32 CThread::GetCurrentId() { return Gear::System::GetTID(); }

// 18004C720  code/core/thread/thread.cpp:103
int CThread::InternalGetAffinity() const { return Gear::Thread::InternalGetAffinity(); }

// 18004C730  code/core/thread/thread.cpp:108
void CThread::InternalSetPriority() { Gear::Thread::InternalSetPriority(); }

// 18004C740  code/core/thread/thread.cpp:113
void CThread::InternalSetPriorityBoost() { Gear::Thread::InternalSetPriorityBoost(); }

// 18004C750  code/core/thread/thread.cpp:118
bool CThread::InternalSetAffinity() { return Gear::Thread::InternalSetAffinity(); }

// 18004C760  code/core/thread/thread.cpp:123
bool CThread::InternalStart(bool newStackSize) { return Gear::Thread::InternalStart(newStackSize); }

// 18004C770  code/core/thread/thread.cpp:135
void CThread::InternalSetThreadName() { Gear::Thread::InternalSetThreadName(); }

static __forceinline TaskAffinity Worker(int core, int thread) {  // our name
    TaskAffinity affinity;
    affinity.SetAffinity((unsigned short)(core | thread << 8));
    return affinity;
}

// 18005FA30  code/core/thread/thread.cpp:143
void CThread::InitPrionities() {
    memset(ms_gpuSyncMode, 0, sizeof(ms_gpuSyncMode));
    const HardwareInfo& hardware = GetHardwareInfo();
    const uint32 cores = hardware.m_coreCount - hardware.m_GPUCount;
    const TaskAffinity all = TaskAffinity::m_affinityAll;

    TaskPrionity engineMT(all, TaskPriority_Normal);
    TaskPrionity renderJobs(all, TaskPriority_Normal);
    renderJobs.RemoveAffinity(Worker(0, 0));
    TaskPrionity engineJobs(all, TaskPriority_Normal);

    ms_prionities[TaskType_EngineTask].SetPrionity(Worker(0, 0), TaskPriority_Normal);
    ms_prionities[TaskType_EngineMTTask] = engineMT;
    ms_prionities[TaskType_RenderTask].SetPrionity(cores >= 2 ? Worker(1, 0) : Worker(0, 1), TaskPriority_Normal);
    ms_prionities[TaskType_PhysicTask].SetPrionity(Worker(0, 0), TaskPriority_Normal);
    ms_prionities[TaskType_AITask].SetPrionity(cores >= 3 ? Worker(2, 0) : Worker(0, 0), TaskPriority_Normal);
    ms_prionities[TaskType_RenderJobs] = renderJobs;
    ms_prionities[TaskType_HPRenderJobs].SetPrionity(renderJobs.GetAffinity(), TaskPriority_High);
    ms_prionities[TaskType_EngineJobs] = engineJobs;

    // Not where the engine and render tasks run.
    TaskPrionity& background = ms_prionities[TaskType_8];
    background.SetPrionity(all, TaskPriority_Low);
    background.RemoveAffinity(ms_prionities[TaskType_EngineTask].GetAffinity());
    background.RemoveAffinity(ms_prionities[TaskType_RenderTask].GetAffinity());
}
}  // namespace Nomad
