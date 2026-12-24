#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/core/runtimeconfig.h"
#include "external/gear/system/platform.h"
#include "fc4_win32.h"

struct SystemInfo {  // SYSTEM_INFO
    uint32 dwOemId;
    uint32 dwPageSize;
    void* lpMinimumApplicationAddress;
    void* lpMaximumApplicationAddress;
    uint64 dwActiveProcessorMask;
    uint32 dwNumberOfProcessors;
    uint32 dwProcessorType;
    uint32 dwAllocationGranularity;
    unsigned short wProcessorLevel;
    unsigned short wProcessorRevision;
};
FC4_WINAPI void GetSystemInfo(SystemInfo* info);
FC4_WINAPI int SetProcessAffinityMask(void* process, uint64 mask);

namespace Gear {
namespace Shears {
// 181CF7140  external/technology-group/framework/gear/private/src/shears/taskdispatcher/hardware_info.cpp:28
HardwareInfo::HardwareInfo() {
    void* process = GetCurrentProcess();
    uint64 processMask, systemMask = 1;
    GetProcessAffinityMask(process, &processMask, &systemMask);
    SetProcessAffinityMask(process, systemMask);

    SystemInfo system;
    GetSystemInfo(&system);
    m_physicalCoreNum = system.dwNumberOfProcessors;
    m_logThreadPerCore = 1;
    uint32 eax, ebx, ecx, edx;
    __asm__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1), "c"(0));
    if (edx & 1u << 28) {  // taken for two threads in each core, but every processor with several cores has it
        m_physicalCoreNum >>= 1;
        m_logThreadPerCore = 2;
    }
    m_satelliteCount = 0;
    m_GPUCount = 1;

    CPUCache cache;
    cache.GetCacheInfo();
    m_L1DCacheLine = Platform::GetRef().m_cacheLineSize;
    m_L1DCache = Platform::GetRef().m_cacheSizes[0];
    m_L2Cache = Platform::GetRef().m_cacheSizes[1];
    m_L1DCacheLine = cache.m_L1DCacheLine ? cache.m_L1DCacheLine : m_L1DCacheLine;
    m_L1DCache = cache.m_L1DCache ? cache.m_L1DCache : m_L1DCache;
    m_L2Cache = cache.m_L2Cache ? cache.m_L2Cache : m_L2Cache;
    m_L3Cache = cache.m_L3Cache ? cache.m_L3Cache : m_L3Cache;  // not set yet
    m_L1DCacheLine = m_L1DCacheLine ? m_L1DCacheLine : 64;
    m_L1DCache = (m_L1DCache ? m_L1DCache : 16) << 10;
    m_L2Cache = (m_L2Cache ? m_L2Cache : 256) << 10;
    m_L3Cache <<= 10;
    BuildStructure();
}

// 181CF1E90  external/technology-group/framework/gear/private/src/shears/taskdispatcher/hardware_info.cpp:156
void HardwareInfo::BuildStructure() {
    uint32 cores = m_physicalCoreNum;
    if (cores > kMaxCores)
        cores = kMaxCores;
    uint32 thread = m_logThreadPerCore;
    uint32 count = cores * thread;
    if (count > kMaxThreads)
        count = kMaxThreads;

    m_coreCount = 0;
    const run_time_config& config = RunTimeConfig::Get();
    m_threadCount = count > (uint32)config.SHEARS_RESERVED_THREADS_COUNT ? count - config.SHEARS_RESERVED_THREADS_COUNT : 1;
    if (m_threadCount < (uint32)config.SHEARS_MINIMUM_THREADS_COUNT)
        m_threadCount = config.SHEARS_MINIMUM_THREADS_COUNT;

    for (uint32 i = 0; i < m_threadCount; i++) {
        if (++thread >= m_logThreadPerCore) {
            CoreInfo& core = m_cores[m_coreCount];
            thread = 0;
            core.m_ID = (unsigned char)m_coreCount;
            core.m_isSatellite = false;
            core.m_isGPU = false;
            m_coreCount++;
        }
        CoreInfo& core = m_cores[m_coreCount - 1];
        LogicalThreadInfo& info = m_logicalThreads[i];
        info.m_core = &core;
        info.m_ID.Struct.m_coreID = core.m_ID;
        info.m_ID.Struct.m_HWThreadID = (unsigned char)thread;
        info.m_isSatellite = core.m_isSatellite;
        info.m_affinity = i;
        info.m_isGPU = core.m_isGPU;
        if (m_physicalCoreNum > 1)
            info.m_name.Format("Core_%d - Thread %d", info.m_ID.Struct.m_coreID, (unsigned char)thread);
        else
            info.m_name.Format("Thread %d", (unsigned char)thread);
    }

    if (m_satelliteCount) {
        CoreInfo& core = m_cores[m_coreCount];
        core.m_ID = (unsigned char)m_coreCount;
        core.m_isSatellite = true;
        core.m_isGPU = false;
        m_coreCount++;
        for (uint32 i = 0; i < m_satelliteCount; i++) {
            LogicalThreadInfo& info = m_logicalThreads[m_threadCount + i];
            info.m_core = &core;
            info.m_ID.Struct.m_HWThreadID = (unsigned char)i;
            info.m_ID.Struct.m_coreID = core.m_ID;
            info.m_isSatellite = core.m_isSatellite;
            info.m_isGPU = core.m_isGPU;
            info.m_affinity = i + m_threadCount;
            info.m_name.Format("SPU_%d", i);
        }
    }

    // With kMaxThreads workers there is no entry left for the GPU: this one lies over the members behind the array.
    for (uint32 i = 0; i < m_GPUCount; i++) {
        CoreInfo& core = m_cores[m_coreCount];
        core.m_ID = (unsigned char)m_coreCount;
        core.m_isSatellite = false;
        core.m_isGPU = true;
        m_coreCount++;
        LogicalThreadInfo& info = m_logicalThreads[m_satelliteCount + m_threadCount + i];
        info.m_core = &core;
        info.m_ID.Struct.m_HWThreadID = 0;
        info.m_ID.Struct.m_coreID = core.m_ID;
        info.m_isSatellite = core.m_isSatellite;
        info.m_affinity = 0;
        info.m_isGPU = core.m_isGPU;
        if (m_GPUCount > 1)
            info.m_name.Format("GPU %d", i);
        else
            info.m_name.Format("GPU");
    }
}
}  // namespace Shears
}  // namespace Gear
