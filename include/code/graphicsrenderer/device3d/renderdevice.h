// CRenderDevice: the engine's device interface, as far as it is used here. The path is ours.
#pragma once
#include "code/core/basic/singleton.h"

namespace Device3D {
namespace RTBlock {
// Who may use the device
enum Enum { Free, Flip, Render, Blocked, BlockedFromFlip, MAX = 0x7FFFFFFF };
}  // namespace RTBlock

class CRenderDevice {
    FC4_SINGLETON(CRenderDevice)
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    virtual void OnResizeSwapChainSurfaces();
    FC4_TEN_VIRTUALS(unk_A)
    FC4_TEN_VIRTUALS(unk_B)
    FC4_TEN_VIRTUALS(unk_C)
    FC4_TEN_VIRTUALS(unk_D)
    FC4_TEN_VIRTUALS(unk_E)
    FC4_TEN_VIRTUALS(unk_F)
    FC4_TEN_VIRTUALS(unk_G)
    virtual void unk_91();
    virtual void unk_92();
    virtual void unk_93();
    virtual void unk_94();
    virtual bool GetIsFullscreen();

    // Takes the device from `from` to `to`, spinning up to `timeout` milliseconds; failing that, waits without end, and
    // spinning too, to take it from `fallbackFrom` to `fallbackTo`.
    static void SetDeviceAccessFallback(RTBlock::Enum from, RTBlock::Enum to, uint32 timeout,
                                        RTBlock::Enum fallbackFrom, RTBlock::Enum fallbackTo);

protected:
    FC4_EXTERN_MEMBER volatile long ms_blockDeviceAccessCS;
};
}  // namespace Device3D
