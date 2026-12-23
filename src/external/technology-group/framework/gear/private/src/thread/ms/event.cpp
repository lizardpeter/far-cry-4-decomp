#include "external/gear/thread/event.h"
#include "fc4_win32.h"

namespace Gear {
// 181CCBF20  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:20
Event::Event(bool signaled, bool autoReset) { _impl = CreateEventA(nullptr, !autoReset, signaled, nullptr); }

// 181CCBF60  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:27
Event::~Event() { CloseHandle(_impl); }

// 181CCBF80  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:47
void Event::SetDone() { SetEvent(_impl); }

// 181CCBF90  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:55
void Event::Reset() { ResetEvent(_impl); }

// 181CCBFA0  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:63
void Event::WaitUntilDone() { WaitForSingleObject(_impl, kInfinite); }

// 181CD1E30  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:81
bool Event::WaitWithTimeout(uint32 milliseconds) {
    return TryWait() || WaitForSingleObject(_impl, milliseconds) == 0;
}

// 181CCBFC0  external/technology-group/framework/gear/private/src/thread/ms/event.cpp:92
bool Event::TryWait() { return WaitForSingleObject(_impl, 0) == 0; }
}  // namespace Gear
