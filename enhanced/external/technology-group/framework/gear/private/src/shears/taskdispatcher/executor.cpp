// P0062. One worker is woken for a task, not all of them (B0085). threads/wakeone.h says why that is enough.
#include "external/gear/shears/task.h"
#include "threads/wakeone.h"
#include "threads/workers.h"

namespace Gear {
namespace Shears {
static_assert(WorkerThread::Sleeping == (int)WakeState::Sleeping && WorkerThread::Incoming == (int)WakeState::Incoming, "");

struct WakeableWorker {
    __forceinline WorkerThread& Get() { return *(WorkerThread*)this; }
    __forceinline bool MayRun(unsigned long mask) { return (Get().GetAffinity().GetMask() & mask) != 0; }
    __forceinline long GetState() { return Get().GetWaitingState(); }
    __forceinline long ExchangeState(long state) { return _InterlockedExchange(&Get().GetWaitingState(), state); }
    __forceinline void Signal() { Get().SignalJob(); }
};

void WakeOneWorker(TaskAffinity affinity) {
    SacArray<WorkerThread*>& workers = GetExecutor().GetWorkers();
    WakeOne((WakeableWorker* const*)workers.Begin(), (uint32)workers.Size(), affinity.GetMask());
}

void Executor::WakeUpWorkingForce(TaskAffinity affinity) {
    WakeOne((WakeableWorker* const*)m_workers.Begin(), (uint32)m_workers.Size(), affinity.GetMask());
}
}  // namespace Shears
}  // namespace Gear
