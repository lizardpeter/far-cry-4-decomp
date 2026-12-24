// P0063. Waiting for jobs: a short look before sleeping, and optionally running some of them (B0084).
#include "runtime/enhanced.h"
#include "runtime/settings.h"
#include "external/gear/shears/task.h"

FC4_ORIGINAL(unsigned short, OriginalWaitTasksDone, "?WaitTasksDone@LTSync@Shears@Gear@@QEAAGGKW4WaitOnFiberMode@123@@Z",
             Gear::Shears::LTSync* self, unsigned short count, uint32 total, int mode);

// The original's lock-free queue and stack. The linker folded the instantiations, so these have other classes' names.
struct QueueNode {
    QueueNode* next;
    void* value;
};
extern "C" QueueNode* QueueRemove(void* queue) __asm__(
    "?InternalRemove@?$LockFreeQueue@PEAVCConstantBufferWrapper@detail@@V?$LockFreeNodeDispenser@"
    "PEAVCConstantBufferWrapper@detail@@@Gear@@@Gear@@AEAAPEAV?$LockFreeNode@PEAVCConstantBufferWrapper@detail@@@2@XZ");
extern "C" void NodePush(void* stack, QueueNode* node) __asm__(
    "?Push@?$LockFreeNodeStack@PEAVCBatchUpdateTask@@@Gear@@QEAAXPEAV?$LockFreeNode@PEAVCBatchUpdateTask@@@2@@Z");

static void* Pop(void* queue, void* const* freeNodes) {
    QueueNode* node = QueueRemove(queue);
    if (!node)
        return nullptr;
    void* value = node->value;
    NodePush(*freeNodes, node);
    return value;
}

namespace Gear {
namespace Shears {
struct EnhancedAccess {
    // What GetNextWorkUnit does first: the queues that have been given work since.
    static void TakeNewWorkloads(WorkerThread* worker) {
        while (Workload* workload = (Workload*)Pop(worker->m_newWorkloads, (void* const*)&worker->m_newWorkloads[0x20]))
            if (!worker->m_workloads.AddWorkload(workload))
                workload->Release();
    }
};

static WorkerThread* CurrentWorker() {
    SacArray<WorkerThread*>& workers = GetExecutor().GetWorkers();
    const uint32 thread = GetCurrentThreadId();
    for (uint32 i = 0; i < workers.Size(); i++)
        if (workers[i] && workers[i]->GetSystemThreadID() == thread)
            return workers[i];
    return nullptr;
}

// Takes a task of `sync` from the queues this worker serves. Only tasks of the group being waited for are run here: they
// have to end before the caller can go on, so running them adds no dependency that wasn't there. A task held by the
// caller's own locks would have hung the original just the same. Queues that only one worker serves are left alone,
// because their order matters; the others never had one.
static LonerTask* TakeTaskOf(LTSync* sync, WorkerThread* worker) {
    EnhancedAccess::TakeNewWorkloads(worker);
    SortedWorkloadArray& workloads = worker->GetWorkloads();
    for (Workload** i = workloads.Begin(); i != workloads.End(); i++) {
        Workload* workload = *i;
        const uint32 workers = workload->m_prionity.GetAffinity().GetMask();
        if (!(workers & (workers - 1)))
            continue;
        for (int tries = 0; tries < 4 && workload->m_pending > 0; tries++) {
            WorkUnit* unit = (WorkUnit*)Pop(workload->unk_10, (void* const*)&workload->unk_10[4]);
            if (!unit)
                break;
            _InterlockedDecrement(&workload->m_pending);
            if (unit->IsLonerTask() && ((LonerTask*)unit)->GetSync() == sync)
                return (LonerTask*)unit;
            // Somebody else's: back to the end, as if scheduled again, which also wakes a worker for it.
            BaseTask* task = unit->m_baseTask;
            task->NotifyComingWorkCount(1);
            task->AddToWorkload(unit);
        }
    }
    return nullptr;
}

unsigned short LTSync::WaitTasksDone(unsigned short count, uint32 total, WaitOnFiberMode mode) {
    if (mode == NoFiberWait && count == 0xFFFF && !AreAllTaskDone()) {
        if (g_settings.run_jobs_while_waiting)
            if (WorkerThread* worker = CurrentWorker())
                while (LonerTask* task = AreAllTaskDone() ? nullptr : TakeTaskOf(this, worker))
                    worker->RunUnit(task);
        // Going to sleep and being woken takes some 10 microseconds, about what the last jobs of a group need. This only
        // reads: once nothing remains the original returns at once, as it does for a group that was done all along.
        for (int spins = 0; spins < 200 && !AreAllTaskDone(); spins++)
            __builtin_ia32_pause();
    }
    return OriginalWaitTasksDone(this, count, total, mode);
}
}  // namespace Shears
}  // namespace Gear
