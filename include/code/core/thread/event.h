// Nomad::CEvent
#pragma once
#include "external/gear/thread/event.h"

namespace Nomad {
class CEvent : public Gear::Event {
public:
    __forceinline CEvent(bool signaled, bool autoReset) : Gear::Event(signaled, autoReset) {}
    bool Wait(uint32 milliseconds);
};
}  // namespace Nomad
