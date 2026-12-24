// Gear::Shears::LTSync: a group of tasks to wait for.
#pragma once
#include "external/gear/thread/event.h"

extern "C" long long _InterlockedCompareExchange64(long long volatile*, long long exchange, long long comparand);
#pragma intrinsic(_InterlockedCompareExchange64)

namespace Gear {
template <class T, int Bits, long long InvalidTicket> class LockFreeFixedSizeQueue;

namespace Shears {
class BaseTask;
class WorkerThread;

// One piece of work for a BaseTask.
class WorkUnit {
public:
    virtual ~WorkUnit();
    virtual bool IsLonerTask() const;
    virtual void OnCompletion();

    BaseTask* m_baseTask;
    const void* m_data;
    void* m_context;
    bool m_immediateCompletion;
};

class LTSync;

class LonerTask : public WorkUnit {
protected:
    LonerTask();

public:
    ~LonerTask();
    bool IsLonerTask() const override;
    void Schedule();
    __forceinline bool IsExecuting() const { return m_activityFlags & 1; }  // scheduled and not finished

private:
    void OnCompletion() override;

protected:
    enum ActivityFlags { Executing = 1, ReleasedBySync = 2 };  // our names

public:
    __forceinline void SetSync(LTSync* sync) { m_LTSync = sync; }
    __forceinline LTSync* GetSync() const { return m_LTSync; }

protected:
    volatile long m_activityFlags;
    void* m_OnCompletionFnc;
    LTSync* m_LTSync;
};
FC4_SIZE(LonerTask, 0x40);

template <class T> class TaskExecutorLocal;

class LTSync {
public:
    enum WaitOnFiberMode { NoFiberWait, UseFiberWait };

    static const unsigned short kWaitForAll = 0xFFFF;

    explicit LTSync(uint32 backlogSize);
    ~LTSync();  // waits for the tasks
    void Schedule(LonerTask* task);
    void InsertSync();  // tasks scheduled after it start when those before it are done
    // Until less than `total` - `count` tasks remain, or none; ~0 waits for all. Returns how many it slept for.
    unsigned short WaitTasksDone(unsigned short count, uint32 total, WaitOnFiberMode mode);
    uint32 GetRemainingTaskCount();
    bool AreAllTaskDone();

protected:
    bool EnableBatchMode(bool enable);  // while on, tasks go to the backlog

private:
    static Event* NewEvent();
    static void FreeEvent(Event* event);

protected:

    enum BacklogUsage { Direct, Draining, SyncInserted, Batch };  // our names

    union LTSyncStatus {
        struct {
            unsigned short m_jobInTheWild;  // at most 65535 at a time
            unsigned short m_waitCount;
            uint32 m_backlogWrite : 15;
            uint32 m_backlogRead : 15;
            uint32 m_backlogUsage : 2;
        };
        long long m_atomic;
        __forceinline uint32 RemainingCount() const {  // our name
            return m_backlogWrite - m_backlogRead + m_jobInTheWild;
        }
    };

    __forceinline bool CompareExchangeStatus(LTSyncStatus& from, LTSyncStatus to) {  // our name
        return _InterlockedCompareExchange64(&m_status, to.m_atomic, from.m_atomic) == from.m_atomic;
    }

    volatile long long m_status;  // an LTSyncStatus
    Event* m_allDoneEvent;
    LockFreeFixedSizeQueue<LonerTask*, 11, -1>* m_collector;  // takes the finished tasks
    LonerTask** m_backlog;
    volatile uint32 m_backlogSize;
};
FC4_SIZE(LTSync, 0x28);
}  // namespace Shears
}  // namespace Gear
