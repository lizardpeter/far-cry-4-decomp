// The lock between the threads that use the device. The original's file isn't known, so this path is ours.
#include "code/graphicsrenderer/device3d/renderdevice.h"

namespace Gear {
namespace Time {
uint32 GetMilliSec();
}
}  // namespace Gear

namespace Device3D {

static __forceinline bool Exchange(volatile long& access, RTBlock::Enum from, RTBlock::Enum to) {  // our name
    return __sync_val_compare_and_swap(&access, (long)from, (long)to) == from;
}

// 180177A40
void CRenderDevice::SetDeviceAccessFallback(RTBlock::Enum from, RTBlock::Enum to, uint32 timeout,
                                            RTBlock::Enum fallbackFrom, RTBlock::Enum fallbackTo) {
    if (Exchange(ms_blockDeviceAccessCS, from, to))
        return;
    if (timeout) {
        const uint32 start = Gear::Time::GetMilliSec();
        while (Gear::Time::GetMilliSec() - start < timeout) {
            if (Exchange(ms_blockDeviceAccessCS, from, to))
                return;
        }
    }
    while (!Exchange(ms_blockDeviceAccessCS, fallbackFrom, fallbackTo)) {
    }
}

}  // namespace Device3D
