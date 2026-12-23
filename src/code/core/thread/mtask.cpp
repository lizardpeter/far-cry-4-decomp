#include "code/core/thread/mtask.h"

FC4_CRT int sprintf(char* string, const char* format, ...);
__forceinline void* operator new(uint64, void* place) { return place; }

FC4_STATIC(int, gs_nScheduler);

// 18004C4F0  code/core/thread/mtask.cpp:13
ITask::ITask(bool autoKill)
    : m_doneEvent(true, false), m_autoKill(autoKill), m_taskSynch(nullptr), m_clientThread(GetCurrentThreadId()) {
    _InterlockedExchange(&m_state, eStateCreated);
}

// 18004C550  code/core/thread/mtask.cpp:21
ITask::~ITask() {
    if (m_taskSynch) {  // End may still hold it
        m_taskSynch->Lock();
        m_taskSynch->Unlock();
    }
}

// code/core/thread/mtask.cpp:32, inlined
__forceinline void ITask::InQueue() {
    m_taskSynch->Lock();
    m_taskSynch->SetScheduled(this);
    _InterlockedExchange(&m_state, eStateQueued);
    m_doneEvent.Reset();
    m_taskSynch->Unlock();
}

// code/core/thread/mtask.cpp:45, inlined
__forceinline void ITask::Begin() {
    m_taskSynch->Lock();
    m_taskSynch->SetProcessing(this);
    _InterlockedExchange(&m_state, eStateProcessing);
    m_taskSynch->Unlock();
}

// code/core/thread/mtask.cpp:57, inlined
__forceinline void ITask::End() {
    m_taskSynch->Lock();
    _InterlockedExchange(&m_state, eStateDone);
    m_doneEvent.SetDone();
    CTaskSynch* synch = m_taskSynch;
    bool autoKill = m_autoKill;
    synch->SetDone(this);
    synch->Unlock();  // from here a task that isn't autoKill may be gone
    if (autoKill)
        delete this;
}

// 18004C590  code/core/thread/mtask.cpp:75
void ITask::Synch() { m_doneEvent.WaitUntilDone(); }

// 18005F940  code/core/thread/mtask.h:72
void CTaskSynchLock::Lock() { m_critSection.Lock(); }

// 18005F950  code/core/thread/mtask.h:76
void CTaskSynchLock::Unlock() { m_critSection.Unlock(); }

// 1800685A0  code/core/thread/mtask.cpp:90
CScheduler::CScheduler(ThreadCreationParam* params, int nbThread, const char* name)
    : m_exitThread(false, false), m_newTask(m_critSection) {
    int scheduler = gs_nScheduler++;
    m_vecThreads.Reserve(nbThread);
    for (int i = 0; i < nbThread; i++)
        m_vecThreads.PushBack(new (CMemMng::NMalloc(sizeof(CSchedulerThread), 0)) CSchedulerThread(this));

    m_nbThread = nbThread;
    for (int i = 0; i < m_nbThread; i++) {
        char threadName[256];
        if (name)
            sprintf(threadName, "CScheduler_%s_%d", name, i);
        else
            sprintf(threadName, "CScheduler_%d_%d", scheduler, i);
        m_vecThreads[i]->SetThreadName(threadName);
        m_vecThreads[i]->Start(1 << params[i].m_processorId, Nomad::CThread::NOMAD_THREAD_PRIORITY_NORMAL,
                               params[i].m_stackSize);
    }
}

// 180065C70  code/core/thread/mtask.cpp:116
CScheduler::~CScheduler() {
    for (int i = 0; i < m_nbThread; i++)
        m_vecThreads[i]->m_waiting.WaitUntilDone();

    m_critSection.Lock();
    m_exitThread.SetDone();
    m_newTask.Broadcast();
    m_critSection.Unlock();

    for (int i = 0; i < m_nbThread; i++) {
        m_vecThreads[i]->BlockUntilStopped(kInfinite);
        delete m_vecThreads[i];
    }
}

// 18006B200  code/core/thread/mtask.cpp:137
void CScheduler::ScheduleTask(ITask* task, int priority, CTaskSynch* synch) {
    m_critSection.Lock();
    if (synch)
        task->SetTaskSynch(synch);
    else if (task->IsAutoKill())
        task->SetTaskSynch(&m_taskSynchDelete);
    else
        task->SetTaskSynch(&m_taskSynchLock);
    task->InQueue();
    m_TaskList[priority].PushBack(task);
    m_newTask.Signal();
    m_critSection.Unlock();
}

// 1800688A0  code/core/thread/mtask.cpp:179
ITask* CScheduler::PopNextTask() {
    m_critSection.Lock();
    ITask* task = nullptr;
    for (int i = 0; i < eSchedPriorityMax; i++) {
        if (!m_TaskList[i].Empty()) {
            task = m_TaskList[i].Front();
            m_TaskList[i].PopFront();
            break;
        }
    }
    m_critSection.Unlock();
    return task;
}

// 18006B320  code/core/thread/mtask.cpp:196
void CScheduler::CSchedulerThread::Run() { m_father->Main(m_waiting); }

// 180068950  code/core/thread/mtask.cpp:202
void CScheduler::Main(Nomad::CEvent& waiting) {
    for (;;) {
        m_critSection.Lock();
        ITask* nextTask = PopNextTask();
        while (!nextTask) {
            if (m_exitThread.TryWait()) {
                m_critSection.Unlock();
                return;
            }
            waiting.SetDone();
            m_newTask.Wait();
            waiting.Reset();
            nextTask = PopNextTask();
        }
        m_critSection.Unlock();
        nextTask->Begin();
        nextTask->Execute();
        nextTask->End();
    }
}
