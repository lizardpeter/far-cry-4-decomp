#include "external/gear/thread/event.h"
#include "fc4_win32.h"

namespace Gear {
// 181CCBEE0  external/technology-group/framework/gear/private/src/thread/ms/conditionvariable.cpp:23
bool WaitSpecific(Event& first, Event& second) {
    void* events[] = {first._impl, second._impl};
    return WaitForMultipleObjects(2, events, false, kInfinite) == 0;
}
}  // namespace Gear
