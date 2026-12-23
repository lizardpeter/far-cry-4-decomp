#pragma once
#include "fc4.h"

namespace Gear {
namespace System {
uint32 GetTID();
void Sleep(uint32 milliseconds);
void YieldCPU();  // SwitchToThread
}  // namespace System
}  // namespace Gear
