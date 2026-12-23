// Gear::Event: a Win32 event.
#pragma once
#include "fc4.h"

namespace Gear {
class Event {
public:
    Event(bool signaled, bool autoReset);
    ~Event();
    void SetDone();
    void Reset();
    void WaitUntilDone();
    bool WaitWithTimeout(uint32 milliseconds);
    bool TryWait();

    void* _impl;
};
FC4_SIZE(Event, 8);

bool WaitSpecific(Event& first, Event& second);  // until either is set; true if it was the first
}  // namespace Gear
