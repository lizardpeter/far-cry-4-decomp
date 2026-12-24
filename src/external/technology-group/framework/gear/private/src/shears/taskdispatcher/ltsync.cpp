#include "external/gear/shears/ltsync.h"
#include "external/gear/core/runtimeconfig.h"
#include "external/gear/shears/control.h"

extern "C" void* _InterlockedCompareExchangePointer(void* volatile*, void* exchange, void* comparand);
#pragma intrinsic(_InterlockedCompareExchangePointer)

namespace Gear {
namespace Shears {
namespace LTSyncUtils {
uint32 ScheduleBacklog(LonerTask** tasks, uint32 count);
}

// 181CD17C0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:54
LTSync::LTSync(uint32 backlogSize)
    : m_allDoneEvent(nullptr), m_collector(nullptr), m_backlog(nullptr), m_backlogSize(backlogSize) {
    m_status = 0;
    if (backlogSize) {
        const ExternalAllocator* allocator = (const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE;
        uint32 size = backlogSize * sizeof(LonerTask*);
        m_backlog = (LonerTask**)allocator->m_extmalloc(size, 4);
        memset(m_backlog, 0, size);
    }
}

// 181CFF340  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:75
LTSync::~LTSync() {
    WaitTasksDone(0xFFFF, 0, UseFiberWait);
    ((const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE)->m_extfree(m_backlog);
}

// 181CF2100  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:160
void LTSync::Schedule(LonerTask* task) {
    for (;;) {
        LTSyncStatus status;
        status.m_atomic = m_status;
        LTSyncStatus next = status;
        bool toBacklog = status.m_backlogUsage == Draining || status.m_backlogUsage == SyncInserted ||
                         (status.m_backlogUsage == Batch && status.m_jobInTheWild != 0 && status.m_backlogWrite < m_backlogSize);
        if (toBacklog) {
            next.m_backlogWrite++;
            if (next.m_backlogWrite > m_backlogSize)
                continue;  // full: tries again until tasks are done
            if (next.m_backlogUsage == SyncInserted)
                next.m_backlogUsage = Draining;
        } else {
            next.m_jobInTheWild++;
        }
        if (!CompareExchangeStatus(status, next))
            continue;

        task->SetSync(this);
        if (toBacklog) {
            LonerTask** slot = &m_backlog[next.m_backlogWrite - 1ull];
            if (!_InterlockedCompareExchangePointer((void* volatile*)slot, task, nullptr))
                return;
            // The backlog has been released past this place already.
            _InterlockedExchangePointer((void* volatile*)slot, nullptr);
        }
        task->Schedule();
        return;
    }
}

// 181CCB9E0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:241
uint32 LTSync::GetRemainingTaskCount() {
    LTSyncStatus status;
    status.m_atomic = m_status;
    return status.RemainingCount();
}

// 181CFD960  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:257
unsigned short LTSync::WaitTasksDone(unsigned short count, uint32 total, WaitOnFiberMode mode) {
    unsigned short waited;
    for (;;) {
        LTSyncStatus status;
        status.m_atomic = m_status;
        uint32 remaining = status.RemainingCount();
        if (remaining == 0 || (remaining < total && count <= total - remaining)) {
            if (m_allDoneEvent) {
                FreeEvent(m_allDoneEvent);
                m_allDoneEvent = nullptr;
            }
            return 0;
        }
        if (!m_allDoneEvent)
            m_allDoneEvent = NewEvent();
        waited = (unsigned short)remaining;
        if (count < waited)
            waited = count;
        LTSyncStatus next = status;
        next.m_waitCount = count == 0xFFFF ? 0xFFFF : waited;
        if (CompareExchangeStatus(status, next))
            break;
    }
    if (mode == UseFiberWait)
        Control::GetInstance().YieldToFiber(ShearsFunctorR<bool>(this, &LTSync::AreAllTaskDone));
    m_allDoneEvent->WaitUntilDone();
    FreeEvent(m_allDoneEvent);
    m_allDoneEvent = nullptr;
    return waited;
}

// 181CF2280  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:393
bool LTSync::EnableBatchMode(bool enable) {
    LTSyncStatus status;
    uint32 released;
    LTSyncStatus next;
    do {
        status.m_atomic = m_status;
        if (status.m_backlogUsage == Draining || status.m_backlogUsage == SyncInserted)
            return false;
        if ((status.m_backlogUsage == Batch) == enable)
            return enable;
        released = status.m_backlogWrite - status.m_backlogRead;
        next = status;
        next.m_jobInTheWild += (unsigned short)released;
        next.m_backlogRead = status.m_backlogWrite;
        next.m_backlogUsage = enable ? Batch : Direct;
    } while (!CompareExchangeStatus(status, next));
    if (released)
        LTSyncUtils::ScheduleBacklog(m_backlog + status.m_backlogRead, released);
    return enable;
}

// 181CCBA20  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:448
bool LTSync::AreAllTaskDone() { return GetRemainingTaskCount() == 0; }
}  // namespace Shears
}  // namespace Gear
