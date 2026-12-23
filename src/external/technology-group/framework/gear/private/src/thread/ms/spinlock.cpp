#include "external/gear/thread/spinlock.h"
#include "external/gear/system/platform.h"
#include "fc4_win32.h"

namespace Gear {
// 181CCC080  external/technology-group/framework/gear/private/src/thread/ms/spinlock.cpp
SpinLock::SpinLock() {
    _impl = (SpinLockImpl*)m_Shadow;
    _impl->locked = 0;
    _impl->count = 0;
    _impl->owner = 0;
    _impl->waiters = 0;
}

// 181CCC0B0  external/technology-group/framework/gear/private/src/thread/ms/spinlock.cpp
SpinLock::~SpinLock() {}

// 181CE0210  external/technology-group/framework/gear/private/src/thread/ms/spinlock.cpp
void SpinLock::Lock() {
    uint32 thread = GetCurrentThreadId();
    if (_impl->owner == thread) {
        _impl->count++;
        return;
    }
    _InterlockedIncrement(&_impl->waiters);
    while (_InterlockedCompareExchange(&_impl->locked, 1, 0) != 0) {
        // The only one waiting spins without a pause.
        if (Platform::GetRef().m_processorCount == 1 || _impl->waiters > 1)
            SwitchToThread();
    }
    _impl->owner = thread;
    _impl->count = 1;
    _InterlockedDecrement(&_impl->waiters);
}

// 181CCC0C0  external/technology-group/framework/gear/private/src/thread/ms/spinlock.cpp
void SpinLock::Unlock() {
    if (_impl->owner == GetCurrentThreadId() && --_impl->count == 0) {
        _impl->owner = 0;
        _impl->locked = 0;
    }
}

// 181CCC100  external/technology-group/framework/gear/private/src/thread/ms/spinlock.cpp
bool SpinLock::TryLock() {
    uint32 thread = GetCurrentThreadId();
    if (_impl->owner == thread) {
        _impl->count++;
        return true;
    }
    if (_InterlockedCompareExchange(&_impl->locked, 1, 0) != 0)
        return false;
    _impl->owner = thread;
    _impl->count = 1;
    return true;
}
}  // namespace Gear
