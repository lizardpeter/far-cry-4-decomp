// Gear::Shears::WorkerThread: one of the job system's threads.
#pragma once
#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/shears/taskpriority.h"
#include "external/gear/thread/thread.h"
#include "fc4_win32.h"

namespace Gear {
namespace Shears {
class Workload;
class WorkUnit;
class WorkerThread;
template <class R> class ShearsFunctorR;

// One of a worker's stacks. With several a task can wait for others and the worker still run them.
class Fiber {
public:
    enum State { Waiting = 1, Yielding = 2 };  // our names

    void SwitchToFiber();

    void* m_handle;
    uint32 m_index;
    volatile uint32 m_state;
    WorkerThread* m_worker;
    unsigned char m_condition[0x18];  // a ShearsFunctorR<bool>: the fiber goes on once it is true
    bool (*m_conditionThunk)(const void* functor, void* object);
};
FC4_SIZE(Fiber, 0x38);

// A worker's workloads, the most important first.
class SortedWorkloadArray {
public:
    WorkUnit* GetNextWorkUnit();
    bool AddWorkload(Workload* workload);  // false if it is there
    __forceinline Workload** Begin() { return m_workloads; }
    __forceinline Workload** End() { return m_workloads + m_size; }

    uint64 unk_0;
    bool unk_8;
    uint64 unk_10;
    uint64 m_size;
    uint64 unk_20;
    Workload** m_workloads;
    unsigned short m_threadID;
};

class WorkerThread : public Thread {
public:
    enum WaitingState { Sleeping, Running, Incoming };

    ~WorkerThread();
    __forceinline uint32 GetSystemThreadID() const { return m_systemThreadID; }
    __forceinline TaskAffinity GetAffinity() const { return m_affinity; }
    __forceinline void WakeUp() {
        if (_InterlockedExchange(&m_waitingState, Incoming) == Sleeping)
            m_waitJob.SetDone();
    }

    // Parts of ExecuteJob, under names of ours.
    __forceinline void RunUnit(WorkUnit* unit);
    __forceinline SortedWorkloadArray& GetWorkloads() { return m_workloads; }
    __forceinline volatile long& GetWaitingState() { return m_waitingState; }
    __forceinline void SignalJob() { m_waitJob.SetDone(); }

private:
    friend struct WorkerThreadOffsets;
    friend class Executor;
    friend class LTSync;
    friend struct EnhancedAccess;  // enhanced/
    WorkerThread(const LogicalThreadInfo& info, bool fastThread, WorkerThread* associatedWorker);
    void Run() override;
    void Terminate();   // and waits for it
    void WaitForJob();  // sleeps until a task comes, unless one came since the last time
    void InternalRun();
    void ThreadInit();
    void ThreadEnd();
    bool ExecuteJob();
    WorkUnit* GetNextWorkUnit();
    bool CheckWaitingFibers();

    SortedWorkloadArray m_workloads;
    unsigned char m_newWorkloads[0x30];  // a LockFreeQueue<Workload*>, at 0x150
    const LogicalThreadInfo* m_logicalThread;
    TaskAffinity m_affinity;
    TaskAffinity m_currentTaskAffinity;
    uint32 m_systemThreadID;
    volatile bool m_finishThread;
    bool m_fastThread;  // workers 0 and 1
    WorkerThread* m_associatedWorker;
    volatile long m_waitingState;
    Event m_waitJob;
    Fiber* m_mainFiber;
    Fiber** m_fibers;
    uint32 m_currentFiber;
    uint32 m_fiberCount;
    uint32 m_freeFibersCount;
    uint32* m_freeFibers;
    int m_waitingFibersCount;
    uint32* m_waitingFibers;
    uint64 unk_1E8;
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
struct WorkerThreadOffsets {
    FC4_OFFSET(WorkerThread, m_affinity, 0x188);
    FC4_OFFSET(WorkerThread, m_finishThread, 0x194);
    FC4_OFFSET(WorkerThread, m_waitJob, 0x1A8);
    FC4_OFFSET(WorkerThread, m_currentFiber, 0x1C0);
    FC4_OFFSET(WorkerThread, m_waitingFibersCount, 0x1D8);
    FC4_OFFSET(WorkerThread, m_waitingFibers, 0x1E0);
    FC4_SIZE(WorkerThread, 0x1F0);
};
#pragma clang diagnostic pop
}  // namespace Shears
}  // namespace Gear
