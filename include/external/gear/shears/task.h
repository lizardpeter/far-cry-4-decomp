// Gear::Shears: the tasks, their queues, and the threads' executor. Offsets are the PC build's; members it doesn't show
// are unk_<offset>. What isn't in the Xbox 360 types has a name of ours.
#pragma once
#include "external/gear/shears/ltsync.h"
#include "external/gear/shears/taskpriority.h"
#include "external/gear/core/runtimeconfig.h"
#include "external/gear/shears/workerthread.h"

namespace Gear {
namespace Shears {
// A lock-free queue of the work units of one BaseTask. m_registered counts the BaseTask and the workers that know it.
class Workload {
public:
    TaskPrionity m_prionity;
    volatile long m_pending;  // scheduled and not taken yet; may be ahead of the queue
    volatile long m_registered;
    uint64 unk_10[5];

private:
    friend class BaseTask;
    friend class WorkerThread;
    friend struct EnhancedAccess;  // enhanced/
    void RegisterToWorkerThreads(TaskPrionity prionity);
    void AddWorkUnit(WorkUnit* unit);
    void Release();
};
FC4_OFFSET(Workload, unk_10, 0x10);

class BaseTask {
public:
    typedef void (*ExecuteFunction)(BaseTask* self, WorkUnit* unit, WorkerThread* worker);

    void NotifyComingWorkCount(uint32 count);  // before AddToWorkload
    void AddToWorkload(WorkUnit* unit);
    __forceinline TaskPrionity GetPrionity() const { return m_prionity; }
    __forceinline Workload* GetWorkload() const { return m_workload; }
    __forceinline void Execute(WorkUnit* unit, WorkerThread* worker) { m_execute(this, unit, worker); }

protected:
    BaseTask();
    ~BaseTask();

    friend struct BaseTaskOffsets;
    Workload* m_workload;
    TaskAffinity m_affinity;
    TaskPrionity m_prionity;
    uint32 unk_10;
    ExecuteFunction m_execute;  // set by the TaskExecutor derived from this
};
struct BaseTaskOffsets {
    FC4_OFFSET(BaseTask, m_prionity, 0xC);
    FC4_OFFSET(BaseTask, m_execute, 0x18);
};

// Something that has BaseTasks to make once the workers exist. A list of them all.
class BaseTaskProvider {
public:
    static void InitializeAll();
};

class Scheduler {  // the finished units, freed by any worker with time
    friend class LonerTask;
    friend class WorkerThread;
    void WorkUnitFinished(WorkUnit* unit);

    FC4_EXTERN_MEMBER volatile long m_lonerTaskCount;

    unsigned char unk_0[0x30];
};
FC4_SIZE(Scheduler, 0x30);

template <class T> class SacArray {
public:
    __forceinline SacArray() : m_interface(nullptr), unk_8(true), m_begin(nullptr), m_end(nullptr) {}
    __forceinline uint64 Size() const { return m_begin ? m_end - m_begin : 0; }
    __forceinline T& operator[](uint64 i) { return m_begin[i]; }
    __forceinline T* Begin() { return m_begin; }
    __forceinline T* End() { return m_end; }
    __forceinline void Create(uint32 size) {  // our name: from nothing, all null
        m_begin = (T*)((const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE)
                      ->m_extmalloc(size * (uint32)sizeof(T), alignof(T));
        for (uint64 i = 0; i < size; i++)
            m_begin[i] = nullptr;
        m_end = m_begin + size;
    }

private:
    void* m_interface;
    bool unk_8;
    T* m_begin;
    T* m_end;
    uint64 unk_20;
};

class SatelliteThread {
public:
    const LogicalThreadInfo* m_logicalThread;
    TaskAffinity m_affinity;
    uint32 m_threadID;
};
class GPUThread {
public:
    const LogicalThreadInfo* m_logicalThread;
    uint32 m_threadID;
};

class WorkloadDispenser {  // LockFreeDispenser<Workload>
    __forceinline WorkloadDispenser() : unk_70(0) {}

    struct alignas(16) Stack {
        __forceinline Stack() : m_head(nullptr), m_count(0) {}
        void* m_head;
        uint64 m_count;
    } m_free, m_nodes;
    SacArray<void*> unk_20;
    SacArray<void*> unk_48;
    uint64 unk_70;
    friend class Executor;
};

class Executor {
public:
    static bool IsWorkerThread();
    __forceinline SacArray<WorkerThread*>& GetWorkers() { return m_workers; }

private:
    friend class LonerTask;
    friend class BaseTask;
    friend class WorkerThread;
    friend struct ExecutorOffsets;
    Executor();
    void WakeUpWorkingForce(TaskAffinity affinity);

    SacArray<WorkerThread*> m_workers;
    SacArray<SatelliteThread*> m_satellites;
    SacArray<GPUThread*> m_GPUs;
    WorkloadDispenser m_workloadDispenser;
};
struct ExecutorOffsets {
    FC4_OFFSET(Executor, m_satellites, 0x28);
    FC4_OFFSET(Executor, m_workloadDispenser, 0x80);
};

__forceinline Scheduler& GetScheduler() { return *(Scheduler*)(g_ControlObjBuffer + 0xC40); }  // our names
__forceinline Executor& GetExecutor() { return *(Executor*)(g_ControlObjBuffer + 0xC70); }

__forceinline void WorkerThread::RunUnit(WorkUnit* unit) {
    BaseTask* task = unit->m_baseTask;
    TaskAffinity previous = m_currentTaskAffinity;
    m_currentTaskAffinity = task->GetPrionity().GetAffinity();
    task->Execute(unit, this);
    bool immediate = unit->m_immediateCompletion;
    m_currentTaskAffinity = previous;
    if (immediate)
        unit->OnCompletion();
    else
        GetScheduler().WorkUnitFinished(unit);
}
}  // namespace Shears
}  // namespace Gear
