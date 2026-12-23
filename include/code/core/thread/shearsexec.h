// Tasks on Gear's scheduler, Shears. A task's type decides its priority and which worker threads may run it.
#pragma once
#include "code/core/basic/callback.h"

namespace Nomad {
enum TaskType {
    TaskType_EngineTask,
    TaskType_RenderTask,
    TaskType_PhysicTask,
    TaskType_AITask,
    TaskType_EngineMTTask,
    TaskType_RenderJobs,
    TaskType_HPRenderJobs,
    TaskType_EngineJobs,
};
}  // namespace Nomad

namespace Gear {
namespace Shears {
class LTSync {
public:
    enum WaitOnFiberMode { NoFiberWait, UseFiberWait };
    static const unsigned short kWaitForAll = 0xFFFF;

    void InsertSync();  // tasks scheduled after it start when those before it are done
    unsigned short WaitTasksDone(unsigned short count, uint32 timeout, WaitOnFiberMode mode);

private:
    uint64 m_data[5];
};
FC4_SIZE(LTSync, 0x28);
}  // namespace Shears
}  // namespace Gear

void ShearsExec(Gear::Shears::LTSync& sync, CSimpleCallback<void()> callback, Nomad::TaskType type);
