// CScheduler: a pool of threads that run ITask objects in order of priority. Shears does this for the game; the only
// user left is the shader compiler of the tools (CShaderVariationGenerator::GenerateAllVariations).
#pragma once
#include "code/core/basic/refcounted.h"
#include "code/core/mem/memmng.h"
#include "code/core/thread/critsection.h"
#include "code/core/thread/event.h"
#include "code/core/thread/thread.h"
#include "fc4_ptrvector.h"

class CTaskSynch;

class ITask {
public:
    enum State { eStateCreated = 1, eStateDone = 2, eStateQueued = 0x10, eStateProcessing = 0x20 };  // our names

    ITask(bool autoKill);
    virtual ~ITask();
    virtual void Execute() = 0;
    void Synch();  // waits until the task is done
    __forceinline void SetTaskSynch(CTaskSynch* synch) { m_taskSynch = synch; }
    __forceinline bool IsAutoKill() const { return m_autoKill; }
    void InQueue();
    void Begin();
    void End();  // deletes the task if it's autoKill

private:
    friend struct TaskOffsets;
    volatile long m_state;
    Nomad::CEvent m_doneEvent;
    bool m_autoKill;
    CTaskSynch* m_taskSynch;
    uint32 m_clientThread;
};
FC4_SIZE(ITask, 0x30);

// Told of a task's progress, with its lock held.
class CTaskSynch : public CRefCounted {
public:
    virtual void Lock();  // empty here, as the rest
    virtual void Unlock();

protected:
    friend class ITask;
    virtual void SetScheduled(ITask* task);
    virtual void SetProcessing(ITask* task);
    virtual void SetDone(ITask* task);
};
FC4_SIZE(CTaskSynch, 0x10);

class CTaskSynchLock : public CTaskSynch {
public:
    void Lock() override;
    void Unlock() override;

private:
    CCritSection m_critSection;
};
FC4_SIZE(CTaskSynchLock, 0x40);

// Gear::ConditionVariable<CCritSection>, then the engine's class that remembers the lock.
class CConditionVariable {
public:
    __forceinline explicit CConditionVariable(CCritSection& lock)
        : _broadcast(false, false), _signal(false, true), _waiters(0), m_critsection(lock) {}

    __forceinline void Wait() {
        CCritSection& lock = m_critsection;
        _InterlockedIncrement(&_waiters);
        lock.Unlock();
        bool broadcast = Gear::WaitSpecific(_broadcast, _signal);
        lock.Lock();
        if (_InterlockedDecrement(&_waiters) == 0 && broadcast)
            _broadcast.Reset();
    }
    __forceinline void Broadcast() {
        if (_InterlockedCompareExchange(&_waiters, 0, 0) > 0)
            _broadcast.SetDone();
    }
    __forceinline void Signal() {
        if (_InterlockedCompareExchange(&_waiters, 0, 0) > 0)
            _signal.SetDone();
    }

private:
    Gear::Event _broadcast;
    Gear::Event _signal;
    volatile long _waiters;
    CCritSection& m_critsection;
};
FC4_SIZE(CConditionVariable, 0x20);

// Gear::SacList<ITask*>: a circular list through its own head.
class CTaskList {  // our name
public:
    struct Node {
        Node* m_prev;
        Node* m_next;
        ITask* m_value;
    };

    __forceinline CTaskList() : m_size(0) { m_prev = m_next = End(); }
    __forceinline ~CTaskList() {
        for (Node* node = m_next; node != End();) {
            Node* next = node->m_next;
            CMemMng::NFree(node);
            node = next;
        }
        m_size = 0;
        m_prev = m_next = End();
    }
    __forceinline bool Empty() { return m_next == End(); }
    __forceinline ITask* Front() { return m_next->m_value; }
    __forceinline void PushBack(ITask* task) {
        Node* last = m_prev;
        Node* node = (Node*)CMemMng::NMalloc(sizeof(Node), 8);
        if (node) {
            node->m_prev = last;
            node->m_next = End();
            last->m_next = node;
            m_prev = node;
            node->m_value = task;
        }
        m_size++;
    }
    __forceinline void PopFront() {
        if (m_size) {
            Node* node = m_next;
            node->m_prev->m_next = node->m_next;
            node->m_next->m_prev = node->m_prev;
            CMemMng::NFree(node);
            m_size--;
        }
    }

private:
    __forceinline Node* End() { return (Node*)this; }

    Node* m_prev;  // the last
    Node* m_next;  // the first
    uint64 m_size;

public:
    uint64 unk_18;
};
FC4_SIZE(CTaskList, 0x20);

class CScheduler {
public:
    enum { eSchedPriorityMax = 3 };  // 0 goes first
    struct ThreadCreationParam {
        int m_processorId;
        int m_stackSize;
    };

    CScheduler(ThreadCreationParam* params, int nbThread, const char* name);
    ~CScheduler();
    void ScheduleTask(ITask* task, int priority, CTaskSynch* synch);

    class CSchedulerThread : public Nomad::CThread {
    public:
        __forceinline explicit CSchedulerThread(CScheduler* father) : m_father(father), m_waiting(false, false) {}
        void Run() override;
        __forceinline void operator delete(void* p) { CMemMng::NFree(p); }

        CScheduler* m_father;
        Nomad::CEvent m_waiting;  // set while the thread has nothing to do
    };

private:
    friend struct SchedulerOffsets;
    void Main(Nomad::CEvent& waiting);
    ITask* PopNextTask();

    CTaskList m_TaskList[eSchedPriorityMax];
    Nomad::CEvent m_exitThread;
    CCritSection m_critSection;
    CConditionVariable m_newTask;
    FC4PtrVector<CSchedulerThread> m_vecThreads;
    int m_nbThread;
    CTaskSynchLock m_taskSynchLock;  // for tasks that others wait for
    CTaskSynch m_taskSynchDelete;    // for tasks that delete themselves
};
FC4_SIZE(CScheduler::CSchedulerThread, 0x128);
FC4_SIZE(CScheduler, 0x120);
