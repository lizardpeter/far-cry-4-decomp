// P0060. One worker for each fast core, 16 at most, and no thread tied to a processor (B0078 to B0083).
#include "runtime/enhanced.h"
#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/core/runtimeconfig.h"
#include "external/gear/system/platform.h"
#include "threads/topology.h"

static __forceinline uint32 Or(uint32 a, uint32 b) { return a ? a : b; }

namespace Gear {
namespace Shears {
// The process keeps the affinity it was started with.
HardwareInfo::HardwareInfo() {
    Topology topology;
    ReadTopology(topology);
    PlanWorkers(g_workerPlan, topology);

    run_time_config& config = RunTimeConfig::Set();
    config.SHEARS_WORKERTHREAD_AUTO_AFFINITY = 2;  // none; WorkerThread::Run says what it prefers
    config.SHEARS_FASTTHREAD_PRIORITY = 1;         // above normal, for the game loop and the renderer
    // -threadcount reserves all but N processors and asks for at least N workers. More than 16 get no tasks.
    if (config.SHEARS_MINIMUM_THREADS_COUNT > WorkerPlan::kMaxWorkers)
        config.SHEARS_MINIMUM_THREADS_COUNT = WorkerPlan::kMaxWorkers;
    m_physicalCoreNum = g_workerPlan.count;
    m_logThreadPerCore = 1;
    m_satelliteCount = 0;
    m_GPUCount = 1;

    CPUCache cache;
    cache.GetCacheInfo();
    const Platform& platform = Platform::GetRef();
    m_L1DCacheLine = Or(Or(cache.m_L1DCacheLine, platform.m_cacheLineSize), 64);
    m_L1DCache = Or(Or(cache.m_L1DCache, platform.m_cacheSizes[0]), 16) << 10;
    m_L2Cache = Or(Or(cache.m_L2Cache, platform.m_cacheSizes[1]), 256) << 10;
    m_L3Cache = cache.m_L3Cache << 10;
    BuildStructure();
    EnhancedLog("cores that can be used:", topology.count);
    EnhancedLog("workers:", m_threadCount);
}
}  // namespace Shears
}  // namespace Gear
