#include "external/gear/shears/task.h"

FC4_WINAPI void SwitchToFiber(void* fiber);
FC4_WINAPI int ConvertFiberToThread();
FC4_WINAPI void DeleteFiber(void* fiber);

namespace Gear {
namespace Shears {
// 181CD1830  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:82
void WorkerThread::Terminate() {
    m_finishThread = true;
    WakeUp();
    BlockUntilStopped(kInfinite);
}

// 181CD1890  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:89
void WorkerThread::WaitForJob() {
    if (_InterlockedCompareExchange(&m_waitingState, Sleeping, Running) == Running)
        m_waitJob.WaitUntilDone();
    _InterlockedExchange(&m_waitingState, Running);
}

// 181D06CA0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:141
void WorkerThread::Run() { InternalRun(); }

// 181D02BA0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:190
void WorkerThread::InternalRun() {
    const run_time_config& config = RunTimeConfig::Get();
    const int spinLoops = m_fastThread ? config.WORKERTHREAD_SPINLOOP_COUNT_FAST_THREAD : config.WORKERTHREAD_SPINLOOP_COUNT;
    ThreadInit();
    int spins = spinLoops;
    while (!m_finishThread) {
        bool worked = ExecuteJob();
        CheckWaitingFibers();
        if (worked) {
            spins = spinLoops;
        } else if (m_waitingFibersCount == 0) {  // a worker with a waiting task never sleeps
            if (spins == 0)
                WaitForJob();  // spins stays 0: it sleeps again if it finds nothing
            else
                spins--;
        }
    }
    GetNextWorkUnit();  // frees the finished units. One it takes is lost
    ThreadEnd();
}

// 181CD8F60  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:328
void WorkerThread::ThreadEnd() {
    const ExternalAllocator* allocator = (const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE;
    for (uint64 i = (long)m_fiberCount; i-- != 0;) {
        if (Fiber* fiber = m_fibers[i]) {
            if (fiber->m_index == 0)
                ConvertFiberToThread();
            else
                DeleteFiber(fiber->m_handle);
            fiber->m_handle = nullptr;
            allocator->m_extfree(fiber);
        }
        m_fibers[i] = nullptr;
    }
    allocator->m_extfree(m_fibers);
    allocator->m_extfree(m_freeFibers);
    allocator->m_extfree(m_waitingFibers);
}

// 181CD18E0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:392
bool WorkerThread::CheckWaitingFibers() {
    for (uint32 i = m_waitingFibersCount; i-- != 0;) {
        const uint32 index = m_waitingFibers[i];
        Fiber* fiber = m_fibers[index];
        if (!fiber->m_conditionThunk(fiber->m_condition, *(void**)(fiber->m_condition + 0x10)))
            continue;
        m_waitingFibersCount--;
        m_waitingFibers[i] = m_waitingFibers[(uint32)m_waitingFibersCount];
        if (m_currentFiber != index) {
            // This thread is about to be busy with the task it goes back to.
            GetExecutor().WakeUpWorkingForce(TaskAffinity::m_affinityLocal);
            fiber->m_worker->m_currentFiber = fiber->m_index;
            ::SwitchToFiber(fiber->m_handle);
        }
        return true;
    }
    return false;
}

// 181CFDC30  external/technology-group/framework/gear/private/src/shears/taskdispatcher/workerthread.cpp:489
bool WorkerThread::ExecuteJob() {
    WorkUnit* unit = GetNextWorkUnit();
    if (!unit)
        return false;
    RunUnit(unit);
    return true;
}
}  // namespace Shears
}  // namespace Gear
