#include "code/graphicstoolbox/device3d/device3d.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

// The original's device has virtual functions and a destructor that isn't one.
#pragma clang diagnostic ignored "-Wdelete-non-abstract-non-virtual-dtor"

namespace Device3D {
// 18018ADB0  code/platforms/xenon/graphicstoolbox/device3d/device3d.cpp:21 on the Xbox 360
void CreateAndInitialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                         MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    CRenderDevice::ms_instance = new CRenderDeviceD3D11;
    CRenderDevice::ms_instance->Initialize(width, height, context, refreshRate, multiSampleType, multiSampleQuality);
}

// 18018AE30  code/platforms/xenon/graphicstoolbox/device3d/device3d.cpp:35 on the Xbox 360
void DestroyDevice() {
    CRenderDevice::ms_instance->Release();
    delete static_cast<CRenderDeviceD3D11*>(CRenderDevice::ms_instance);
    CRenderDevice::ms_instance = nullptr;
}

// 180120090
void IDeviceObject::SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) {
    m_device->_SetRenderTarget(index, surface);
}

// 1801200E0
void IDeviceObject::SetDepthStencil(CSmartPtr<CSurface> surface) { m_device->_SetDepthStencil(surface); }
}  // namespace Device3D
