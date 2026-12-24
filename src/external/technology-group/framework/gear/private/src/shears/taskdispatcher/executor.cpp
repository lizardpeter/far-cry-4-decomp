#include "code/core/mem/dunianew.h"
#include "external/gear/shears/task.h"

namespace Gear {
namespace Shears {
static __forceinline void* Allocate(uint32 size, uint32 alignment) {  // our name
    return ((const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE)->m_extmalloc(size, alignment);
}

// 181CF6D00  external/technology-group/framework/gear/private/src/shears/taskdispatcher/executor.cpp:60
Executor::Executor() {
    TaskAffinity::InitDefaultAffinity();
    const HardwareInfo& hardware = GetHardwareInfo();
    if (m_workers.Size() == 0) {
        m_workers.Create(hardware.m_threadCount);
        if (hardware.m_satelliteCount)
            m_satellites.Create(hardware.m_satelliteCount);
        if (hardware.m_GPUCount)
            m_GPUs.Create(hardware.m_GPUCount);
    }

    const run_time_config& config = RunTimeConfig::Get();
    WorkerThread* associated = nullptr;  // workers 2n and 2n + 1 know each other
    for (uint32 i = hardware.m_threadCount; i-- != 0;) {
        const LogicalThreadInfo& info = hardware.m_logicalThreads[i];
        bool fastThread = i <= 1;
        int priority = config.SHEARS_THREAD_PRIORITY;
        if (fastThread && hardware.m_threadCount > 2)
            priority = config.SHEARS_FASTTHREAD_PRIORITY;
        WorkerThread* worker = new (Allocate(sizeof(WorkerThread), 16)) WorkerThread(info, fastThread, associated);
        associated = associated ? nullptr : worker;
        m_workers[i] = worker;
        worker->StartThread(priority, config.SHEARS_THREAD_STACK_SIZE,
                            config.SHEARS_WORKERTHREAD_AUTO_AFFINITY == 2 ? -1 : 1 << (info.m_affinity & 31));
        worker->BlockUntilStarted(kInfinite);
    }
    for (uint32 i = hardware.m_satelliteCount; i-- != 0;) {
        SatelliteThread* satellite = (SatelliteThread*)Allocate(sizeof(SatelliteThread), 8);
        satellite->m_logicalThread = &hardware.m_logicalThreads[hardware.m_threadCount + i];
        satellite->m_affinity = TaskAffinity::m_affinityAll;
        satellite->m_threadID = 0x80000000 + i;
        m_satellites[i] = satellite;
    }
    for (uint32 i = hardware.m_GPUCount; i-- != 0;) {
        GPUThread* gpu = (GPUThread*)Allocate(sizeof(GPUThread), 8);
        gpu->m_logicalThread = &hardware.m_logicalThreads[hardware.m_satelliteCount + hardware.m_threadCount + i];
        gpu->m_threadID = 0xC0000000 + i;
        m_GPUs[i] = gpu;
    }
    BaseTaskProvider::InitializeAll();
}

// 181CD16E0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/executor.cpp:283
void Executor::WakeUpWorkingForce(TaskAffinity affinity) {
    if (TaskAffinity::m_affinityLocal.GetMask() & affinity.GetMask()) {
        for (uint32 i = 0; i < m_workers.Size(); i++) {
            if (m_workers[i] && m_workers[i]->GetAffinity().GetMask() & affinity.GetMask())
                m_workers[i]->WakeUp();
        }
    }
}

// 181CD8CA0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/executor.cpp:308
bool Executor::IsWorkerThread() {
    Executor& executor = GetExecutor();
    const uint32 thread = GetCurrentThreadId();
    if (executor.m_workers.Size()) {
        for (WorkerThread** worker = executor.m_workers.Begin(); worker != executor.m_workers.End(); worker++) {
            if (*worker && (*worker)->GetSystemThreadID() == thread)
                return true;
        }
    }
    if (executor.m_satellites.Size()) {
        for (SatelliteThread** satellite = executor.m_satellites.Begin(); satellite != executor.m_satellites.End();
             satellite++) {
            if ((*satellite)->m_threadID == thread)
                return true;
        }
    }
    return false;
}
}  // namespace Shears
}  // namespace Gear
