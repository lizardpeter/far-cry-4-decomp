#include "code/graphicstoolbox/device3d/vertexdeclaration.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
// 18017BBD0
void CVertexDeclaration::Set(IDeviceObject& device) { device.GetStateCache()->SetInputLayout(m_inputLayout); }

// 180192450
void CVertexDeclaration::AddRef() { ++m_refcount; }

// 1801217C0
void CVertexDeclaration::Release() {
    if (--m_refcount == 0) {
        m_inputLayout->Release();
        delete this;
    }
}
}  // namespace Device3D
