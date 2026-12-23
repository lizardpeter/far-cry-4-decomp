// CVertexBuffer. Beside the buffer itself there is always a staging copy, for locks that read.
#pragma once
#include "code/core/containers/vector.h"
#include "code/graphicstoolbox/device3d/device3denum.h"
#include "external/d3d11/d3d11.h"

namespace Device3D {
class IDeviceObject;

class CVertexBuffer {
public:
    void Initialize(uint32 vertexCount, uint32 stride, VertexBufferCreationFlag::Enum flags);
    void Initialize(const void* data, uint32 size, bool unused, VertexBufferCreationFlag::Enum flags);

    // ReadOnly copies the buffer to the staging one and waits for the GPU to finish it.
    bool Lock(uint32 offset, uint32 size, void** data, LockType::Enum lockType);
    void Unlock();
    void Release();
    void SetStreamSource(IDeviceObject& device, uint32 stream, uint32 offset, uint32 stride);

private:
    void Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, VertexBufferCreationFlag::Enum flags);
    void CreateViews(uint32 size, bool raw);
    bool Lock(ID3D11Buffer* buffer, uint32 offset, void** data, D3D11_MAP mapType);

public:
    uint32 m_refcount;  // not interlocked
    ID3D11Buffer* m_vertexBuffer;
    bool m_isDynamic;
    uint32 m_size;
    LockType::Enum m_lockType;    // ~0 when not locked
    ndVector<char> m_lockedData;  // of a Normal lock
    ID3D11Buffer* m_stagingBuffer;
    ID3D11ShaderResourceView* m_shaderResourceViews[8];  // with the TBUFFER flag
};
FC4_OFFSET(CVertexBuffer, m_vertexBuffer, 0x8);
FC4_OFFSET(CVertexBuffer, m_lockType, 0x18);
FC4_OFFSET(CVertexBuffer, m_stagingBuffer, 0x30);
FC4_SIZE(CVertexBuffer, 0x78);

CVertexBuffer* CreateVertexBuffer(uint32 vertexCount, uint32 stride, VertexBufferCreationFlag::Enum flags);
CVertexBuffer* CreateVertexBuffer(const void* data, uint32 size, bool unused, VertexBufferCreationFlag::Enum flags);
}  // namespace Device3D
