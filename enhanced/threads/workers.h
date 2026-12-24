// What the replacements in the job system share.
#pragma once
#include "external/gear/shears/task.h"

namespace Gear {
namespace Shears {
void WakeOneWorker(TaskAffinity affinity);
}
}  // namespace Gear
