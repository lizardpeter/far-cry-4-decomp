// P0064. A waiter that gives way (B0086).
#include "external/gear/thread/spinlock.h"
#include "external/gear/system/platform.h"
#include "fc4_win32.h"

FC4_WINAPI void Sleep(uint32 milliseconds);

namespace Gear {
// The lock is taken by the same compare and exchange as before, and given back by the original's Unlock, so who holds it
// is decided as it was. Only what a waiter does between its attempts is new:
// - It looks with plain reads, which leave the line shared, and tries only when the lock looks free.
// - 1, 2, 4 ... 64 pauses between looks, a few microseconds in all.
// - Then it offers its processor to others, and after a while sleeps for a tick. SwitchToThread alone could starve a
//   holder that waits for a processor on another core's queue; Sleep(1) can't.
void SpinLock::Lock() {
    uint32 thread = GetCurrentThreadId();
    if (_impl->owner == thread) {
        _impl->count++;
        return;
    }
    if (_InterlockedCompareExchange(&_impl->locked, 1, 0) != 0) {
        _InterlockedIncrement(&_impl->waiters);
        int round = Platform::GetRef().m_processorCount == 1 ? 7 : 0;
        do {
            while (_impl->locked) {
                if (round < 7) {
                    for (int i = 0; i < 1 << round; i++)
                        __builtin_ia32_pause();
                } else if (round < 7 + 32) {
                    SwitchToThread();
                } else {
                    Sleep(1);
                }
                if (round < 7 + 32)
                    round++;
            }
        } while (_InterlockedCompareExchange(&_impl->locked, 1, 0) != 0);
        _InterlockedDecrement(&_impl->waiters);
    }
    _impl->owner = thread;
    _impl->count = 1;
}
}  // namespace Gear
