#include "external/gear/shears/task.h"
#include "threads/topology.h"
#include "threads/workers.h"

FC4_WINAPI void SwitchToFiber(void* fiber);

namespace Gear {
namespace Shears {
// P0060. The worker says which processor it prefers, where the original was tied to one.
void WorkerThread::Run() {
    PlaceWorker(m_logicalThread->m_affinity);
    InternalRun();
}

// P0062. As the original, but wakes every worker itself: this one won't look for work now (threads/wakeone.h).
bool WorkerThread::CheckWaitingFibers() {
    for (uint32 i = m_waitingFibersCount; i-- != 0;) {
        const uint32 index = m_waitingFibers[i];
        Fiber* fiber = m_fibers[index];
        if (!fiber->m_conditionThunk(fiber->m_condition, *(void**)(fiber->m_condition + 0x10)))
            continue;
        m_waitingFibersCount--;
        m_waitingFibers[i] = m_waitingFibers[(uint32)m_waitingFibersCount];
        if (m_currentFiber != index) {
            SacArray<WorkerThread*>& workers = GetExecutor().GetWorkers();
            for (uint32 k = 0; k < workers.Size(); k++)
                if (workers[k])
                    workers[k]->WakeUp();
            fiber->m_worker->m_currentFiber = fiber->m_index;
            ::SwitchToFiber(fiber->m_handle);
        }
        return true;
    }
    return false;
}

// P0062. As the original, and wakes another worker for each queue that isn't empty yet before it starts.
bool WorkerThread::ExecuteJob() {
    WorkUnit* unit = GetNextWorkUnit();
    if (!unit)
        return false;
    for (Workload** workload = m_workloads.Begin(); workload != m_workloads.End(); workload++)
        if ((*workload)->m_pending > 0)
            WakeOneWorker((*workload)->m_prionity.GetAffinity());
    RunUnit(unit);
    return true;
}
}  // namespace Shears
}  // namespace Gear
