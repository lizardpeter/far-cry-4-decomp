#include "external/gear/shears/task.h"

namespace Gear {
namespace Shears {
// 181CED1A0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/basetask.cpp:109
void BaseTask::NotifyComingWorkCount(uint32 count) {
    if (_InterlockedExchangeAdd(&m_workload->m_pending, count) == 0)
        m_workload->RegisterToWorkerThreads(m_prionity);
}

// 181CE4AE0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/basetask.cpp:123
void BaseTask::AddToWorkload(WorkUnit* unit) {
    m_workload->AddWorkUnit(unit);
    GetExecutor().WakeUpWorkingForce(m_prionity.GetAffinity());
}
}  // namespace Shears
}  // namespace Gear
