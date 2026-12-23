// CIndexBuffer: 16-bit indices, always. As CVertexBuffer, it keeps a staging copy.
#pragma once
#include "code/core/containers/vector.h"
#include "code/graphicstoolbox/device3d/device3denum.h"
#include "external/d3d11/d3d11.h"

namespace Device3D {
class IDeviceObject;

class CIndexBuffer {
public:
    void Initialize(uint32 indexCount, IndexBufferCreationFlag::Enum flags);
    void Initialize(const void* data, uint32 size, bool unused, IndexBufferCreationFlag::Enum flags);
    bool Lock(uint32 offset, uint32 size, void** data, LockType::Enum lockType);  // Normal and ReadOnly only
    void Unlock();
    void SetIndices(IDeviceObject& device);

private:
    void Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, IndexBufferCreationFlag::Enum flags);
    void CreateViews(uint32 size, bool raw);

public:
    ID3D11ShaderResourceView* m_shaderResourceView;  // with the TBUFFER_RAW flags
    uint32 m_refcount;                               // not interlocked
    ID3D11Buffer* m_indexBuffer;
    uint32 m_indexCount;
    LockType::Enum m_lockType;    // ~0 when not locked
    ndVector<char> m_lockedData;  // of a Normal lock
    ID3D11Buffer* m_stagingBuffer;
};
FC4_OFFSET(CIndexBuffer, m_indexBuffer, 0x10);
FC4_OFFSET(CIndexBuffer, m_lockType, 0x1c);
FC4_OFFSET(CIndexBuffer, m_stagingBuffer, 0x30);
FC4_SIZE(CIndexBuffer, 0x38);

CIndexBuffer* CreateIndexBuffer(uint32 indexCount, IndexBufferCreationFlag::Enum flags);
CIndexBuffer* CreateIndexBuffer(const void* data, uint32 size, bool unused, IndexBufferCreationFlag::Enum flags);
}  // namespace Device3D
