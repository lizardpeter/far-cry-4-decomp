#include "code/graphicstoolbox/device3d/vertexbuffer.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
// 18017B780  The buffer as an array of each format a vertex can have. Shaders pick the views by those formats' order.
void CVertexBuffer::CreateViews(uint32 size, bool raw) {
    D3D11_SHADER_RESOURCE_VIEW_DESC desc;
    if (raw) {
        desc.Format = DXGI_FORMAT_R32_TYPELESS;
        desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        desc.BufferEx.FirstElement = 0;
        desc.BufferEx.NumElements = size / 4;
        desc.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
        CRenderDevice::GetInstance()->GetD3D11Device()->CreateShaderResourceView(m_vertexBuffer, &desc,
                                                                                 &m_shaderResourceViews[0]);
        return;
    }
    static const struct {
        DXGI_FORMAT m_format;
        uint32 m_size;
    } formats[] = {
        {DXGI_FORMAT_R16G16_SINT, 4},        {DXGI_FORMAT_R16G16B16A16_SINT, 8},   {DXGI_FORMAT_R8G8B8A8_UNORM, 4},
        {DXGI_FORMAT_R16G16B16A16_SNORM, 8}, {DXGI_FORMAT_R32G32B32A32_FLOAT, 16}, {DXGI_FORMAT_R16G16_SNORM, 4},
        {DXGI_FORMAT_R16G16B16A16_FLOAT, 8}, {DXGI_FORMAT_R16G16_FLOAT, 4},
    };
    desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    desc.Buffer.FirstElement = 0;
    for (int i = 0; i < 8; ++i) {
        desc.Format = formats[i].m_format;
        desc.Buffer.NumElements = size / formats[i].m_size;
        CRenderDevice::GetInstance()->GetD3D11Device()->CreateShaderResourceView(m_vertexBuffer, &desc,
                                                                                 &m_shaderResourceViews[i]);
    }
}

// 18017B9A0
bool CVertexBuffer::Lock(ID3D11Buffer* buffer, uint32 offset, void** data, D3D11_MAP mapType) {
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (CRenderDeviceD3D11::GetInstance()->Map<ID3D11Buffer, D3D11_BUFFER_DESC>(buffer, 0, mapType, mapped) < 0)
        return false;
    *data = static_cast<char*>(mapped.pData) + offset;
    return true;
}

// 18017BA50  code/platforms/xenon/graphicstoolbox/device3d/vertexbuffernative.cpp:116 on the Xbox 360, as the rest
void CVertexBuffer::SetStreamSource(IDeviceObject& device, uint32 stream, uint32 offset, uint32 stride) {
    device.GetStateCache()->SetVBFast(device, stream, m_vertexBuffer, stride, offset, false);
}

// 18017E1A0
void CVertexBuffer::Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, VertexBufferCreationFlag::Enum flags) {
    const bool useAsBuffer = (flags & VertexBufferCreationFlag::TBUFFER) != 0;
    const bool useAsRawBuffer =
        (flags & VertexBufferCreationFlag::TBUFFER_RAW) == VertexBufferCreationFlag::TBUFFER_RAW;
    const bool isDynamic = (flags & VertexBufferCreationFlag::DYNAMIC) != 0;

    D3D11_BUFFER_DESC desc;
    if (isDynamic)
        desc.Usage = D3D11_USAGE_DYNAMIC;
    else if ((flags & VertexBufferCreationFlag::IMMUTABLE) && data && data->pSysMem)
        desc.Usage = D3D11_USAGE_IMMUTABLE;
    else
        desc.Usage = D3D11_USAGE_DEFAULT;
    m_size = size;
    m_isDynamic = isDynamic;
    desc.ByteWidth = size;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER | (useAsBuffer ? D3D11_BIND_SHADER_RESOURCE : 0);
    desc.CPUAccessFlags = isDynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    desc.MiscFlags = useAsRawBuffer ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS : 0;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, data, &m_vertexBuffer) < 0)
        m_vertexBuffer = nullptr;

    // Every buffer has its twin in main memory, though few are ever read.
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, data, &m_stagingBuffer) < 0)
        m_stagingBuffer = nullptr;

    if (useAsBuffer && m_vertexBuffer)
        CreateViews(size, useAsRawBuffer);
}

// 18017E2F0
void CVertexBuffer::Initialize(const void* data, uint32 size, bool, VertexBufferCreationFlag::Enum flags) {
    D3D11_SUBRESOURCE_DATA initialData;  // the pitches don't matter for a buffer
    initialData.pSysMem = data;
    Initialize(&initialData, size, flags);
}

// 18017E310
void CVertexBuffer::Initialize(uint32 vertexCount, uint32 stride, VertexBufferCreationFlag::Enum flags) {
    Initialize(static_cast<const D3D11_SUBRESOURCE_DATA*>(nullptr), vertexCount * stride, flags);
}

// 180188BD0
bool CVertexBuffer::Lock(uint32 offset, uint32, void** data, LockType::Enum lockType) {
    m_lockType = lockType;
    CRenderStats::Increment(CRenderStats::GetInstance()->m_vertexBufferLockCount);
    *data = nullptr;
    switch (lockType) {
        case LockType::Normal:
            m_lockedData.Resize(m_size);  // of the whole buffer, and not of its contents
            *data = m_lockedData.Begin() + offset;
            return true;
        case LockType::ReadOnly: {
            D3D11_BUFFER_DESC desc;
            m_vertexBuffer->GetDesc(&desc);
            if (desc.Usage != D3D11_USAGE_IMMUTABLE)  // whose staging copy is as good as new
                CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(m_stagingBuffer, m_vertexBuffer);
            return Lock(m_stagingBuffer, offset, data, D3D11_MAP_READ);  // waits for the GPU
        }
        case LockType::Discard: return Lock(m_vertexBuffer, offset, data, D3D11_MAP_WRITE_DISCARD);
        case LockType::NoOverwrite: return Lock(m_vertexBuffer, offset, data, D3D11_MAP_WRITE_NO_OVERWRITE);
        default: return false;
    }
}

// 180188D10
void CVertexBuffer::Unlock() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    switch (m_lockType) {
        case LockType::Normal:
            device->_GetD3D11DeviceContext()->UpdateSubresource(m_vertexBuffer, 0, nullptr, m_lockedData.Begin(),
                                                                m_lockedData.Size(), 0);
            m_lockedData.Resize(0);  // keeps the memory
            break;
        case LockType::ReadOnly: device->Unmap(m_stagingBuffer, 0); break;
        case LockType::Discard:
        case LockType::NoOverwrite: device->Unmap(m_vertexBuffer, 0); break;
        default: break;
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}
}  // namespace Device3D
