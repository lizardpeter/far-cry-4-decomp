#include "external/gear/shears/task.h"

namespace Gear {
namespace Shears {
// 181CED2B0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/lonertask.cpp:107
void LonerTask::Schedule() {
    long flags;  // the other bits are whatever was on the stack
    __asm__("" : "=r"(flags));
    _InterlockedExchange(&m_activityFlags, (flags & ~ReleasedBySync) | Executing);
    _InterlockedIncrement(&Scheduler::m_lonerTaskCount);
    m_baseTask->NotifyComingWorkCount(1);
    m_baseTask->AddToWorkload(this);
}
}  // namespace Shears
}  // namespace Gear
