#include "code/core/thread/event.h"

namespace Nomad {
// 18004C4E0  code/core/thread/event.cpp:7
bool CEvent::Wait(uint32 milliseconds) { return WaitWithTimeout(milliseconds); }
}  // namespace Nomad
