// Occlusion tests: the PC build has only COcclusionQuery.
#pragma once
#include "code/graphicstoolbox/device3d/device3denum.h"
#include "external/d3d11/d3d11.h"

namespace Device3D {
class IDeviceObject;

class IOcclusionTest {
public:
    virtual ~IOcclusionTest() {;}  // Restore the base vtable when the derived query dies.
    virtual void AddRef() = 0;
    virtual void Release() = 0;
    // For EOcclusionQuery_Use: whether to draw. Otherwise starts counting.
    virtual bool Begin(IDeviceObject& device, EOcclusionQuery query) = 0;
    virtual void End(IDeviceObject& device, EOcclusionQuery query) = 0;
    virtual bool GetResult(uint32& visiblePixels, bool wait) = 0;
    virtual bool IsFullyIssued() const;
};

IOcclusionTest* CreateOcclusionTest(EOcclusionType type);
void ReleaseOcclusionTest(IOcclusionTest* test, EOcclusionType type);
}  // namespace Device3D
