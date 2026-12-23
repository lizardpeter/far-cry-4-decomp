// Gear::Platform: what Gear found out about the computer. Member names are ours; the Xbox 360 build has none.
#pragma once
#include "fc4.h"

namespace Gear {
class Platform {
public:
    Platform();
    __forceinline static Platform& GetRef() {
        static Platform g_Platform;
        return g_Platform;
    }

    uint32 m_processorCount;  // GetSystemInfo's: logical processors, of one group (64 at most)
    uint32 m_logicalProcessorCount;  // the same number
    int m_cacheLineSize;
    int m_cacheSizes[3];
    unsigned char unk_18[0x138];
};
FC4_SIZE(Platform, 0x150);
}  // namespace Gear
