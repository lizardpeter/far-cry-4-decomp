// Gear::Shears::HardwareInfo: the processors the job system makes workers for.
#pragma once
#include "fc4.h"
#include "external/gear/string/geardefaultstring.h"

namespace Gear {
namespace Shears {
// What TaskAffinity takes for a worker.
union ThreadIDBuilder {
    struct {
        unsigned char m_coreID;
        unsigned char m_HWThreadID;  // in the core
    } Struct;
    unsigned short m_ID;
};

struct CoreInfo {
    unsigned char m_ID;
    bool m_isSatellite;  // a PlayStation 3 SPU
    bool m_isGPU;
};

class LogicalThreadInfo {
public:
    GearDefaultString m_name;
    CoreInfo* m_core;
    ThreadIDBuilder m_ID;
    uint32 m_affinity;  // the number of the logical processor
    bool m_isSatellite;
    bool m_isGPU;
};
FC4_SIZE(LogicalThreadInfo, 0x30);

// The sizes of the caches, as CPUID gives them. Member names are ours.
struct CPUCache {
    void GetCacheInfo();
    void FillCacheInfoIntel();
    void FillCacheInfoOthers();

    uint32 unk_0[3];
    uint32 m_L1DCache;  // KB
    uint32 unk_10;
    uint32 m_L1DCacheLine;
    uint32 unk_18;
    uint32 m_L2Cache;  // KB
    uint32 unk_20[2];
    uint32 m_L3Cache;  // KB
    uint32 unk_2C[2];
};
FC4_SIZE(CPUCache, 0x34);

class HardwareInfo {
public:
    enum { kMaxCores = 32, kMaxThreads = 32 };  // our names

    uint64 m_frequency;
    uint32 m_coreCount;             // the GPU included
    CoreInfo m_cores[kMaxCores];
    uint32 m_threadCount;
    LogicalThreadInfo m_logicalThreads[kMaxThreads];  // processors, satellites, then the GPU
    uint32 m_satelliteCount;
    uint32 m_GPUCount;
    uint32 m_L1DCacheLine;
    uint32 m_L1DCache;
    uint32 m_L2Cache;
    uint32 m_L3Cache;
    uint32 m_logThreadPerCore;
    uint32 m_physicalCoreNum;

    __forceinline uint32 GetTotalThreadCount() const { return m_threadCount + m_satelliteCount + m_GPUCount; }  // our name
    // The place of a thread's id among m_logicalThreads, from the last; -1 if it has none.
    __forceinline int GetThreadIndex(unsigned short id) const {
        int i = GetTotalThreadCount();
        while (i-- != 0) {
            if (m_logicalThreads[i].m_ID.m_ID == id)
                break;
        }
        return i;
    }

private:
    HardwareInfo();
    void BuildStructure();
};
FC4_OFFSET(HardwareInfo, m_threadCount, 0x6C);
FC4_OFFSET(HardwareInfo, m_satelliteCount, 0x670);
FC4_SIZE(HardwareInfo, 0x690);

FC4_EXTERN unsigned char g_ControlObjBuffer[];  // the Control object, made in place

__forceinline const HardwareInfo& GetHardwareInfo() {  // our name for Control::GetInstance().GetHardwareInfo()
    return *(const HardwareInfo*)(g_ControlObjBuffer + 0x4B0);
}
}  // namespace Shears
}  // namespace Gear
