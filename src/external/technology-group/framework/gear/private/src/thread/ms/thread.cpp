#include "external/gear/thread/thread.h"
#include "external/gear/core/runtimeconfig.h"
#include "fc4_win32.h"

extern "C" uint64 _beginthreadex(void* security, uint32 stackSize, unsigned int (*start)(void*), void* argument,
                                 uint32 flags, uint32* threadId);

namespace Gear {
class ThreadAccessor {
public:
    static unsigned int ThreadRunCallback(void* argument);
};

struct ThreadNameInfo {  // our name: what a debugger wants with exception 0x406D1388
    uint32 dwType;
    const char* szName;
    uint32 dwThreadID;
    uint32 dwFlags;
};

// 181CCC160  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:63
bool Thread::InternalSetAffinity() {
    if (m_Affinity == -1)
        return false;
    if (GetVersion() >= 0x80000000)  // Windows 95 has one processor
        return m_Affinity == 1;
    // The int is sign extended: processor 31 asks for 31 to 63.
    return !m_handle || SetThreadAffinityMask(m_handle, (long long)m_Affinity) != 0;
}

// 181D10770  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:115
unsigned int ThreadAccessor::ThreadRunCallback(void* argument) {
    Thread* thread = (Thread*)argument;
    thread->InternalSetThreadName();
    thread->ThreadEntryPoint(thread, thread, nullptr);
    return 0;
}

// 181CE02D0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:129
Thread::Thread() {
    m_state = Stopped;
    m_handle = nullptr;
    ResetEvent(m_StopEvent._impl);
}

// 181CED8C0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:135
Thread::~Thread() {
    WaitThreadCompletion();
    Reset();
}

// 181CCC1D0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:142
void Thread::Reset() {
    if (m_handle)
        CloseHandle(m_handle);
    m_state = Stopped;
    m_handle = nullptr;
    ResetEvent(m_StopEvent._impl);
}

// 181CCC210  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:161
void Thread::InternalSetThreadName() {
    if (RunTimeConfig::Get().THREAD_NAME_ENABLE != 2 || !m_ThreadName[0] || !m_handle)
        return;
    ThreadNameInfo info = {0x1000, m_ThreadName, m_ThreadId, 0};
    __try {
        RaiseException(0x406D1388, 0, sizeof(info) / sizeof(uint32), (const uint64*)&info);
    } __except (1) {
    }
}

// 181CFDCF0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:211
bool Thread::InternalStart(bool /*newStackSize*/) {
    AutoLock<SpinLock> lock(m_threadLock);
    if (m_state != Stopped)
        return false;
    if (m_handle)
        Reset();

    uint32 threadId;
    m_handle = (void*)_beginthreadex(nullptr, m_StackSize, ThreadAccessor::ThreadRunCallback, this, kCreateSuspended,
                                     &threadId);
    if (!m_handle) {
        Reset();
        return false;
    }
    m_ThreadId = threadId;
    SetState(Paused);
    InternalSetAffinity();
    InternalSetPriority();
    InternalSetPriorityBoost();
    Resume(true);
    return true;
}

// 181CE9940  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:276
void Thread::Pause() {
    if (GetCurrentThreadId() == m_ThreadId)
        return;
    AutoLock<SpinLock> lock(m_threadLock);
    if (m_state == Running || m_state == Paused) {
        SuspendThread(m_handle);
        SetState(Paused);
    }
}

// 181CE9A50  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:308
bool Thread::Resume(bool force) {
    AutoLock<SpinLock> lock(m_threadLock);
    if (m_state != Paused)
        return false;
    uint32 suspended;  // the suspend count before each call
    do {
        suspended = ResumeThread(m_handle);
    } while (force && suspended > 1);
    if (suspended > 1)
        return false;
    AutoLock<SpinLock> stateLock(m_stateLock);
    if (m_state != Stopped)  // it may already have ended
        m_state = Running;
    return true;
}

// 181CCC280  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:356
void Thread::InternalSetPriority() {
    if (m_handle)
        SetThreadPriority(m_handle, m_Priority);
}

// 181CCC2B0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:367
void Thread::InternalSetPriorityBoost() {
    if (m_handle)
        SetThreadPriorityBoost(m_handle, !m_PriorityBoost);
}

// 181CCC2E0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp
int Thread::InternalGetAffinity() const { return 1; }

// 181CCC2F0  external/technology-group/framework/gear/private/src/thread/ms/thread.cpp:384
bool Thread::BlockUntilStopped(uint32 milliseconds) {
    return !m_handle || WaitForSingleObject(m_handle, milliseconds) != kWaitTimeout;
}
}  // namespace Gear
