#include "external/gear/shears/hardwareinfo.h"
#include "external/gear/shears/taskpriority.h"

namespace Gear {
namespace Shears {
TaskAffinity TaskAffinity::m_affinityAll;
TaskAffinity TaskAffinity::m_affinityFirst;
TaskAffinity TaskAffinity::m_affinityAllButFirst;
TaskAffinity TaskAffinity::m_affinityLastOne;
TaskAffinity TaskAffinity::m_affinityLocal;
TaskAffinity TaskAffinity::m_affinitySatellite;

// 181CD8A20  external/technology-group/framework/gear/private/src/shears/taskdispatcher/affinity.cpp:35
void TaskAffinity::InitDefaultAffinity() {
    const HardwareInfo& hardware = GetHardwareInfo();
    const uint32 threads = hardware.m_threadCount;

    m_affinityFirst.m_affinityMask = 1u << (hardware.GetThreadIndex(0) & 31);
    m_affinityLastOne.m_affinityMask =
        1u << (hardware.GetThreadIndex(hardware.m_logicalThreads[threads - 1].m_ID.m_ID) & 31);
    m_affinityLocal.m_affinityMask = m_affinityLastOne.m_affinityMask * 2 - 1;
    m_affinitySatellite.m_affinityMask = ((1u << (hardware.m_satelliteCount & 31)) - 1) << (threads & 31);
    m_affinityAll.m_affinityMask = m_affinityLocal.m_affinityMask | m_affinitySatellite.m_affinityMask;
    m_affinityAllButFirst = m_affinityAll;
    if (threads > 1)
        m_affinityAllButFirst.RemoveAffinity(0);
}

// 181CD1620  external/technology-group/framework/gear/private/src/shears/taskdispatcher/affinity.cpp:58
void TaskAffinity::SetAffinity(unsigned short id) {
    m_affinityMask |= 1u << (GetHardwareInfo().GetThreadIndex(id) & 31);
}

// 181CD1680  external/technology-group/framework/gear/private/src/shears/taskdispatcher/affinity.cpp:64
void TaskAffinity::RemoveAffinity(unsigned short id) {
    m_affinityMask &= ~(1u << (GetHardwareInfo().GetThreadIndex(id) & 31));
}
}  // namespace Shears
}  // namespace Gear
