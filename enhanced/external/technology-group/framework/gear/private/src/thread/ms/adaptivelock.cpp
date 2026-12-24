// P0064. The engine makes its critical sections with a spin count of 0, so a thread that meets one held for nanoseconds
// (the heap, the queues) goes to the kernel (B0087). Windows' own heap spins 4,000 times; a pause has taken ten times as
// long since Skylake, so 400. Only how long a waiter looks before it sleeps changes, not what the lock does.
#include "external/gear/thread/adaptivelock.h"
#include "fc4_win32.h"

namespace Gear {
void AdaptiveLock::Construct(uint32 spinCount) {
    if (spinCount == ~0ul)
        spinCount = 0x1000;
    else if (spinCount == 0)
        spinCount = 400;
    _impl = m_Shadow;
    InitializeCriticalSectionAndSpinCount(_impl, spinCount);
}
}  // namespace Gear
