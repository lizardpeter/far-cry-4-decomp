// Gear::AdaptiveLock and CCritSection. The PC build has no m_name.
#pragma once
#include "fc4.h"

namespace Gear {
class AdaptiveLock {
public:
    void Lock();
    void Unlock();
    bool TryLock();

private:
    void Construct(uint32 spinCount);

public:
    void* _impl;                  // points at m_Shadow, a CRITICAL_SECTION
    unsigned char m_Shadow[40];
};
}  // namespace Gear

class CCritSection : public Gear::AdaptiveLock {};
FC4_SIZE(CCritSection, 0x30);
