// Gear::Shears::LTSync: a group of tasks to wait for.
#pragma once
#include "external/gear/thread/event.h"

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
    volatile long m_activityFlags;
    void* m_OnCompletionFnc;
    LTSync* m_LTSync;
};
FC4_SIZE(LonerTask, 0x40);

template <class T> class TaskExecutorLocal;

class LTSync {
public:
    enum WaitOnFiberMode { NoFiberWait, UseFiberWait };

    explicit LTSync(uint32 backlogSize);
    ~LTSync();  // waits for the tasks
    void Schedule(LonerTask* task);
    uint32 GetRemainingTaskCount();
    bool AreAllTaskDone();

protected:
    bool EnableBatchMode(bool enable);  // while on, tasks go to the backlog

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

    volatile long long m_status;  // an LTSyncStatus
    Event* m_allDoneEvent;
    LockFreeFixedSizeQueue<LonerTask*, 11, -1>* m_collector;  // takes the finished tasks
    LonerTask** m_backlog;
    volatile uint32 m_backlogSize;
};
FC4_SIZE(LTSync, 0x28);
}  // namespace Shears
}  // namespace Gear
