// Gear::Shears::WorkerThread: one of the job system's threads. Only the members its reconstructed functions use.
#pragma once
#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/shears/taskpriority.h"
#include "external/gear/thread/thread.h"
#include "fc4_win32.h"

namespace Gear {
namespace Shears {
class WorkerThread : public Thread {
public:
    enum WaitingState { Sleeping, Running, Incoming };

    ~WorkerThread();

private:
    friend struct WorkerThreadOffsets;
    void Run() override;
    void Terminate();   // and waits for it
    void WaitForJob();  // sleeps until a task comes, unless one came since the last time
    __forceinline void WakeUp() {
        if (_InterlockedExchange(&m_waitingState, Incoming) == Sleeping)
            m_waitJob.SetDone();
    }

    unsigned char unk_118[0x68];
    const LogicalThreadInfo* m_logicalThread;
    TaskAffinity m_affinity;
    TaskAffinity m_currentTaskAffinity;
    uint32 m_systemThreadID;
    volatile bool m_finishThread;
    bool m_fastThread;  // workers 0 and 1
    WorkerThread* m_associatedWorker;
    volatile long m_waitingState;
    Event m_waitJob;
    unsigned char unk_1B0[0x40];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
struct WorkerThreadOffsets {
    FC4_OFFSET(WorkerThread, m_affinity, 0x188);
    FC4_OFFSET(WorkerThread, m_finishThread, 0x194);
    FC4_OFFSET(WorkerThread, m_waitJob, 0x1A8);
    FC4_SIZE(WorkerThread, 0x1F0);
};
#pragma clang diagnostic pop
}  // namespace Shears
}  // namespace Gear
