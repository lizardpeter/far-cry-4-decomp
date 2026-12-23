#include "external/gear/shears/ltsync.h"
#include "external/gear/core/runtimeconfig.h"

namespace Gear {
namespace Shears {
// 181CD17C0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:54
LTSync::LTSync(uint32 backlogSize)
    : m_allDoneEvent(nullptr), m_collector(nullptr), m_backlog(nullptr), m_backlogSize(backlogSize) {
    m_status = 0;
    if (backlogSize) {
        const ExternalAllocator* allocator = (const ExternalAllocator*)RunTimeConfig::Get().MEMSINGLEALLOCATOR_INSTANCE;
        uint32 size = backlogSize * sizeof(LonerTask*);
        m_backlog = (LonerTask**)allocator->m_extmalloc(size, 4);
        memset(m_backlog, 0, size);
    }
}

// 181CCB9E0  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:241
uint32 LTSync::GetRemainingTaskCount() {
    LTSyncStatus status;
    status.m_atomic = m_status;
    return status.RemainingCount();
}

// 181CCBA20  external/technology-group/framework/gear/private/src/shears/taskdispatcher/ltsync.cpp:448
bool LTSync::AreAllTaskDone() { return GetRemainingTaskCount() == 0; }
}  // namespace Shears
}  // namespace Gear
