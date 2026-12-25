// CSystemDetectionHelper: the game's one way to the hardware's description. The original loads systemdetection64.dll for
// as long as somebody is between BeginQuery and EndQuery. The MAP has no source file for it; the folder is a guess.
#pragma once
#include "fc4.h"

namespace Gear {
namespace SystemDetection {
class Hardware;
}
}  // namespace Gear

class CSystemDetectionHelper {
public:
    static void BeginQuery();
    static void EndQuery();
    static Gear::SystemDetection::Hardware* GetHardwareInfo();
    static void UpdateDxFutureLevel(unsigned long major, unsigned long minor);  // of the Direct3D device
    static float GetCPUScore();  // the number of cores. 2 and 4 are the steps for the first settings
    static float GetGPUScore();  // 0 to 5, for the first settings
};
