// Gear::AdaptiveLock: a CRITICAL_SECTION.
#pragma once
#include "fc4.h"

namespace Gear {
class AdaptiveLock {
public:
    AdaptiveLock();  // spins 4096 times before it waits
    __forceinline AdaptiveLock(uint32 spinCount) { Construct(spinCount); }
    ~AdaptiveLock();
    void Lock();
    void Unlock();
    bool TryLock();

private:
    void Construct(uint32 spinCount);  // ~0 is the default count, 0 doesn't spin

public:
    void* _impl;                  // points at m_Shadow, a CRITICAL_SECTION
    unsigned char m_Shadow[40];
};
FC4_SIZE(AdaptiveLock, 0x30);
}  // namespace Gear
