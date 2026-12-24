// Tasks on Gear's scheduler, Shears. A task's type decides its priority and which worker threads may run it.
#pragma once
#include "code/core/basic/callback.h"
#include "external/gear/shears/ltsync.h"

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

void ShearsExec(Gear::Shears::LTSync& sync, CSimpleCallback<void()> callback, Nomad::TaskType type);
