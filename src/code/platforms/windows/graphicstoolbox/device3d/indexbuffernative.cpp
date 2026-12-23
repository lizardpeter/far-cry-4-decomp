#include "code/graphicstoolbox/device3d/indexbuffer.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
// 18017A1E0
void CIndexBuffer::CreateViews(uint32 size, bool raw) {
    if (!raw)
        return;
    D3D11_SHADER_RESOURCE_VIEW_DESC desc;
    desc.Format = DXGI_FORMAT_R32_TYPELESS;
    desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
    desc.BufferEx.FirstElement = 0;
    desc.BufferEx.NumElements = size / 4;
    desc.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateShaderResourceView(m_indexBuffer, &desc,
                                                                             &m_shaderResourceView);
}

// 18017A240  code/platforms/xenon/graphicstoolbox/device3d/indexbuffernative.cpp:60 on the Xbox 360, as the rest
void CIndexBuffer::SetIndices(IDeviceObject& device) {
    ID3D11Buffer* buffer = m_indexBuffer;
    SStateCache* stateCache = device.GetStateCache();
    if (stateCache->m_indexBuffer != buffer) {
        device.GetD3D11DeviceContext()->IASetIndexBuffer(buffer, DXGI_FORMAT_R16_UINT, 0);
        stateCache->m_indexBuffer = buffer;
    }
}

// 18017D9A0
void CIndexBuffer::Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, IndexBufferCreationFlag::Enum flags) {
    const bool useAsBuffer = (flags & IndexBufferCreationFlag::TBUFFER) != 0;
    const bool useAsRawBuffer = (flags & IndexBufferCreationFlag::TBUFFER_RAW) == IndexBufferCreationFlag::TBUFFER_RAW;
    const bool isDynamic = (flags & IndexBufferCreationFlag::DYNAMIC) != 0;

    D3D11_BUFFER_DESC desc;
    if (isDynamic)
        desc.Usage = D3D11_USAGE_DYNAMIC;
    else if ((flags & IndexBufferCreationFlag::IMMUTABLE) && data)
        desc.Usage = D3D11_USAGE_IMMUTABLE;
    else
        desc.Usage = D3D11_USAGE_DEFAULT;
    desc.ByteWidth = size;
    desc.BindFlags = D3D11_BIND_INDEX_BUFFER | (useAsBuffer ? D3D11_BIND_SHADER_RESOURCE : 0);
    desc.CPUAccessFlags = isDynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    desc.MiscFlags = useAsRawBuffer ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS : 0;
    m_indexCount = size / 2;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, data, &m_indexBuffer) < 0) {
        m_indexBuffer = nullptr;
        m_indexCount = 0;
    }

    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, data, &m_stagingBuffer) < 0)
        m_stagingBuffer = nullptr;

    if (useAsBuffer && m_indexBuffer)
        CreateViews(size, useAsRawBuffer);
}

// 18017DAE0
void CIndexBuffer::Initialize(const void* data, uint32 size, bool, IndexBufferCreationFlag::Enum flags) {
    D3D11_SUBRESOURCE_DATA initialData;
    initialData.pSysMem = data;
    Initialize(&initialData, size, flags);
}

// 18017DB00
void CIndexBuffer::Initialize(uint32 indexCount, IndexBufferCreationFlag::Enum flags) {
    Initialize(static_cast<const D3D11_SUBRESOURCE_DATA*>(nullptr), indexCount * 2, flags);
}

// 180188470
bool CIndexBuffer::Lock(uint32 offset, uint32, void** data, LockType::Enum lockType) {
    CRenderStats::Increment(CRenderStats::GetInstance()->m_indexBufferLockCount);
    *data = nullptr;
    if (lockType == LockType::Normal) {
        m_lockedData.Resize(static_cast<uint64>(m_indexCount) * 2);
        *data = m_lockedData.Begin() + offset;
        m_lockType = LockType::Normal;
        return true;
    }
    if (lockType == LockType::ReadOnly) {
        D3D11_BUFFER_DESC desc;
        m_indexBuffer->GetDesc(&desc);
        if (desc.Usage != D3D11_USAGE_IMMUTABLE)
            CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(m_stagingBuffer, m_indexBuffer);
        D3D11_MAPPED_SUBRESOURCE mapped;
        if (CRenderDeviceD3D11::GetInstance()->Map<ID3D11Buffer, D3D11_BUFFER_DESC>(m_stagingBuffer, 0, D3D11_MAP_READ,
                                                                                    mapped) < 0)
            return false;
        *data = static_cast<char*>(mapped.pData) + offset;
        m_lockType = LockType::ReadOnly;
        return true;
    }
    return false;  // and no Discard or NoOverwrite, dynamic or not
}

// 1801885B0
void CIndexBuffer::Unlock() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    switch (m_lockType) {
        case LockType::Normal:
            device->_GetD3D11DeviceContext()->UpdateSubresource(m_indexBuffer, 0, nullptr, m_lockedData.Begin(),
                                                                m_lockedData.Size(), 0);
            m_lockedData.Resize(0);
            break;
        case LockType::ReadOnly: device->Unmap(m_stagingBuffer, 0); break;
        default: break;
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}
}  // namespace Device3D
