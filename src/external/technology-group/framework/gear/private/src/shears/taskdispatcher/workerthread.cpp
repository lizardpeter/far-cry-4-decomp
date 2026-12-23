#include "external/gear/shears/workerthread.h"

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
}  // namespace Shears
}  // namespace Gear
