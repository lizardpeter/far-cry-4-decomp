#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/core/runtimeconfig.h"

namespace Gear {
namespace Shears {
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
