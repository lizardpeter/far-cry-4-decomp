// Gear::ThreadBase and Gear::Thread.
#pragma once
#include "external/gear/thread/event.h"
#include "external/gear/thread/spinlock.h"

namespace Gear {
class LocalStorage {
public:
    LocalStorage* m_list[2];
    uint32 m_ThreadId;
    uint64 m_TlsArray[8];
};
FC4_SIZE(LocalStorage, 0x58);

class Thread;

class ThreadBase : public LocalStorage {
    friend struct ThreadOffsets;

public:
    enum State { Stopped, Starting, Running, Paused, Destroying };

    ThreadBase();
    virtual ~ThreadBase();
    virtual void Pause() = 0;
    virtual bool Resume(bool force) = 0;
    virtual int GetAffinityMask();
    virtual bool BlockUntilStarted(uint32 milliseconds);
    virtual bool BlockUntilStopped(uint32 milliseconds);
    virtual void Run() = 0;

protected:
    virtual bool Join(uint32 milliseconds);

protected:
    virtual bool InternalStart(bool newStackSize) = 0;

    virtual int InternalGetAffinity() const;
    virtual void InternalSetPriority();
    virtual void InternalSetPriorityBoost();
    virtual bool InternalSetAffinity();
    virtual void InternalSetThreadName();
    void WaitThreadCompletion();
    void ThreadEntryPoint(Thread* thread, LocalStorage* storage, void* argument);  // runs the thread's Run

public:
    __forceinline void SetThreadName(const char* name) {
        uint32 i = 0;
        for (; name[i] && i < sizeof(m_ThreadName) - 1; i++)
            m_ThreadName[i] = name[i];
        m_ThreadName[i] = 0;
        if (m_state != Stopped)
            InternalSetThreadName();
    }
    // A stack size of 0 keeps the one it has.
    __forceinline bool StartThread(int priority, uint32 stackSize, int affinity) {
        bool newStackSize = false;
        m_Affinity = affinity;
        m_wasStartThreadCalled = true;
        m_Priority = priority;
        if (stackSize) {
            newStackSize = m_StackSize != stackSize;
            m_StackSize = stackSize;
        }
        return InternalStart(newStackSize);
    }
    __forceinline void SetPriority(int priority) {
        m_Priority = priority;
        if (m_state != Stopped)
            InternalSetPriority();
    }

protected:
    __forceinline void SetState(State state) {  // our name
        AutoLock<SpinLock> lock(m_stateLock);
        m_state = state;
    }

    volatile int m_state;
    SpinLock m_stateLock;
    SpinLock m_threadLock;
    char m_ThreadName[64];
    Event m_StartEvent;
    Event m_StopEvent;
    int unk_F8;
    int m_Priority;
    int m_Affinity;  // -1 leaves it to the system
    uint32 m_StackSize;
    bool m_PriorityBoost;
    bool m_wasStartThreadCalled;
};

class Thread : public ThreadBase {
public:
    Thread();
    ~Thread();
    void Pause() override;
    bool Resume(bool force) override;  // force: undoes every Pause, not one
    bool BlockUntilStopped(uint32 milliseconds) override;

protected:
    bool InternalStart(bool newStackSize) override;

public:
    int InternalGetAffinity() const override;

protected:
    void InternalSetPriority() override;
    void InternalSetPriorityBoost() override;
    bool InternalSetAffinity() override;
    void InternalSetThreadName() override;
    void Reset();

    friend class ThreadAccessor;
    void* m_handle;
    friend struct ThreadOffsets;
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
struct ThreadOffsets {
    FC4_OFFSET(Thread, m_ThreadId, 0x18);
    FC4_OFFSET(Thread, m_state, 0x60);
    FC4_OFFSET(Thread, m_threadLock, 0x88);
    FC4_OFFSET(Thread, m_ThreadName, 0xA8);
    FC4_OFFSET(Thread, m_StopEvent, 0xF0);
    FC4_OFFSET(Thread, m_StackSize, 0x104);
    FC4_OFFSET(Thread, m_handle, 0x110);
};
#pragma clang diagnostic pop
FC4_SIZE(Thread, 0x118);
}  // namespace Gear
