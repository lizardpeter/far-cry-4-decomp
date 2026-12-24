// P0060. How many processors, cores and packages there are, from Windows. The original runs on each processor in turn and
// compares APIC ids: it overran its arrays with 32 processors or more (B0077), and on AMD left the whole process on one
// processor, to be undone later by HardwareInfo.
#include "code/core/hardwareinfocpu.h"
#include "threads/topology.h"

static bool Count(uint32* logical, uint32* cores, uint32* packages) {
    Topology topology;
    ReadTopology(topology);
    *logical = topology.logicalCount;
    *cores = topology.coreCount;
    *packages = topology.packageCount ? topology.packageCount : 1;
    return true;
}

namespace Private {
bool CPUCount(uint32* logical, uint32* cores, uint32* packages) { return Count(logical, cores, packages); }
bool AMDCPUCount(uint32* logical, uint32* cores, uint32* packages) { return Count(logical, cores, packages); }
}  // namespace Private
