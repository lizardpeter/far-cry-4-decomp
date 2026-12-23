// CCritSection. The PC build has no m_name.
#pragma once
#include "external/gear/thread/adaptivelock.h"

class CCritSection : public Gear::AdaptiveLock {
public:
    __forceinline CCritSection() : Gear::AdaptiveLock(0) {}
};
FC4_SIZE(CCritSection, 0x30);
