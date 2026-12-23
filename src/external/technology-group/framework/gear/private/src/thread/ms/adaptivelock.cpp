#include "external/gear/thread/adaptivelock.h"
#include "fc4_win32.h"

namespace Gear {
// 181CCBDE0  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp:33
void AdaptiveLock::Construct(uint32 spinCount) {
    if (spinCount == ~0ul)
        spinCount = 0x1000;
    _impl = m_Shadow;
    if (spinCount)
        InitializeCriticalSectionAndSpinCount(_impl, spinCount);
    else
        InitializeCriticalSection(_impl);
}

// 181CD1E00  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp
AdaptiveLock::AdaptiveLock() { Construct(~0ul); }

// 181CCBE10  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp
AdaptiveLock::~AdaptiveLock() { DeleteCriticalSection(_impl); }

// 181CCBE20  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp
void AdaptiveLock::Lock() { EnterCriticalSection(_impl); }

// 181CCBE30  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp
void AdaptiveLock::Unlock() { LeaveCriticalSection(_impl); }

// 181CCBE40  external/technology-group/framework/gear/private/src/thread/ms/adaptivelock.cpp
bool AdaptiveLock::TryLock() { return TryEnterCriticalSection(_impl) != 0; }
}  // namespace Gear
