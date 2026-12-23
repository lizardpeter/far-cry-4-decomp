#include "external/gear/thread/semaphore.h"
#include "fc4_win32.h"

namespace Gear {
// 181CCBFE0  external/technology-group/framework/gear/private/src/thread/ms/semaphore.cpp:19
Semaphore::Semaphore(uint32 count, uint32 maximum) { _impl = CreateSemaphoreA(nullptr, count, maximum, nullptr); }

// 181CCC010  external/technology-group/framework/gear/private/src/thread/ms/semaphore.cpp
Semaphore::~Semaphore() { CloseHandle(_impl); }

// 181CCC020  external/technology-group/framework/gear/private/src/thread/ms/semaphore.cpp:37
void Semaphore::Lock() { WaitForSingleObject(_impl, kInfinite); }

// 181CCC040  external/technology-group/framework/gear/private/src/thread/ms/semaphore.cpp:58
void Semaphore::Unlock() { ReleaseSemaphore(_impl, 1, nullptr); }
}  // namespace Gear
