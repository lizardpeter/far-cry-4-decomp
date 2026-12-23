#include "external/gear/shears/ltsync.h"
#include "external/gear/system/system.h"

// 18004C5E0  code/core/thread/shearsexec.cpp:305
void ShearsSafeSchedule(Gear::Shears::LTSync& sync, Gear::Shears::LonerTask* task) {
    while (sync.GetRemainingTaskCount() >= 0x7FFF)  // the most a group counts
        Gear::System::YieldCPU();
    sync.Schedule(task);
}
