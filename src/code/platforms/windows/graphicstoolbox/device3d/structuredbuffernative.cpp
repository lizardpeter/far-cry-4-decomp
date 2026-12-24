#include "code/graphicstoolbox/device3d/structuredbuffer.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

// The view descriptions are statics of Initialize in the original, one for each kind of buffer, filled in at every call.
#define VIEW_DESC(type, name, scope)                                                                             \
    extern type name __asm__(scope "??Initialize@CStructuredBufferTypeless@Device3D@@QEAAXKKPEAXW4Enum@"         \
                                   "StructuredBufferCreationType@3@@Z@4U" #type "@@A");                          \
    type name
VIEW_DESC(D3D11_UNORDERED_ACCESS_VIEW_DESC, counterUAV, "?descUAV@?BH@");
VIEW_DESC(D3D11_UNORDERED_ACCESS_VIEW_DESC, argumentsUAV, "?descUAV@?BK@");
VIEW_DESC(D3D11_UNORDERED_ACCESS_VIEW_DESC, rawUAV, "?descUAV@?BN@");
VIEW_DESC(D3D11_SHADER_RESOURCE_VIEW_DESC, argumentsSRV, "?desc@?CD@");
VIEW_DESC(D3D11_SHADER_RESOURCE_VIEW_DESC, rawSRV, "?desc@?CG@");

namespace Device3D {
// 18017A790
void CStructuredBufferTypeless::Initialize(uint32 elementCount, uint32 elementSize, void* data,
                                           StructuredBufferCreationType::Enum creationType) {
    m_elementCount = elementCount;
    m_creationType = creationType;
    const bool isArguments = (creationType & StructuredBufferCreationType::INDIRECT_ARGUMENTS) ==
                             StructuredBufferCreationType::INDIRECT_ARGUMENTS;
    const bool isRaw = (creationType & StructuredBufferCreationType::RAW) == StructuredBufferCreationType::RAW;
    const bool isDynamic = creationType == StructuredBufferCreationType::DYNAMIC;  // with nothing else
    if (isArguments && elementSize != 4)
        return;

    D3D11_BUFFER_DESC desc;
    desc.ByteWidth = elementCount * elementSize;
    desc.Usage = isDynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (creationType & StructuredBufferCreationType::UNORDERED_ACCESS)
        desc.BindFlags |= D3D11_BIND_UNORDERED_ACCESS;
    desc.CPUAccessFlags = isDynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    desc.MiscFlags = isRaw         ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS
                     : isArguments ? D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS
                                   : D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = elementSize;
    D3D11_SUBRESOURCE_DATA contents;
    contents.pSysMem = data;
    contents.SysMemPitch = 0;
    contents.SysMemSlicePitch = 0;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, data ? &contents : nullptr, &m_buffer);
    m_elementSize = elementSize;
    m_size = desc.ByteWidth;

    if (desc.BindFlags & D3D11_BIND_UNORDERED_ACCESS) {
        const D3D11_UNORDERED_ACCESS_VIEW_DESC* view = nullptr;
        if ((creationType & StructuredBufferCreationType::COUNTER) == StructuredBufferCreationType::COUNTER) {
            counterUAV.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
            counterUAV.Format = DXGI_FORMAT_UNKNOWN;
            counterUAV.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_COUNTER;
            counterUAV.Buffer.NumElements = elementCount;
            view = &counterUAV;
        }
        if (isArguments) {
            argumentsUAV.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
            argumentsUAV.Format = DXGI_FORMAT_R32_UINT;
            argumentsUAV.Buffer.Flags = 0;
            argumentsUAV.Buffer.NumElements = elementCount;
            view = &argumentsUAV;
        }
        if (isRaw) {
            rawUAV.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
            rawUAV.Format = DXGI_FORMAT_R32_TYPELESS;
            rawUAV.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
            rawUAV.Buffer.NumElements = elementCount * (elementSize / 4);
            view = &rawUAV;
        }
        CRenderDevice::GetInstance()->GetD3D11Device()->CreateUnorderedAccessView(m_buffer, view, &m_unorderedAccessView);
    }
    if (desc.BindFlags & D3D11_BIND_SHADER_RESOURCE) {
        const D3D11_SHADER_RESOURCE_VIEW_DESC* view = nullptr;
        if (isArguments) {
            argumentsSRV.Format = DXGI_FORMAT_R32_UINT;
            argumentsSRV.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            argumentsSRV.BufferEx.FirstElement = 0;
            argumentsSRV.BufferEx.NumElements = elementCount;
            argumentsSRV.BufferEx.Flags = 0;
            view = &argumentsSRV;
        }
        if (isRaw) {
            rawSRV.Format = DXGI_FORMAT_R32_TYPELESS;
            rawSRV.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
            rawSRV.BufferEx.FirstElement = 0;
            rawSRV.BufferEx.NumElements = elementCount * (elementSize / 4);
            rawSRV.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
            view = &rawSRV;
        }
        CRenderDevice::GetInstance()->GetD3D11Device()->CreateShaderResourceView(m_buffer, view, &m_shaderResourceView);
    }
    if (!isDynamic) {
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;
        CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, nullptr, &m_stagingBuffer);
    }
}

// 18017AAB0
bool CStructuredBufferTypeless::Lock(ID3D11Buffer* buffer, uint32 firstElement, void** data, D3D11_MAP mapType) {
    const uint32 offset = m_elementSize * firstElement;
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (CRenderDeviceD3D11::GetInstance()->Map<ID3D11Buffer, D3D11_BUFFER_DESC>(buffer, 0, mapType, mapped) < 0)
        return false;
    *data = static_cast<char*>(mapped.pData) + offset;
    return true;
}

// 18017AB60
bool CStructuredBufferTypeless::CopyResource() {
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(m_stagingBuffer, m_buffer);
    return true;
}

// 18017ABA0
bool CStructuredBufferTypeless::Map(uint32 firstElement, void** data, LockType::Enum lockType) {
    m_lockType = lockType;
    switch (lockType) {
        case LockType::ReadOnly: return Lock(m_stagingBuffer, firstElement, data, D3D11_MAP_READ);
        case LockType::Discard: return Lock(m_buffer, firstElement, data, D3D11_MAP_WRITE_DISCARD);
        case LockType::NoOverwrite: return Lock(m_buffer, firstElement, data, D3D11_MAP_WRITE_NO_OVERWRITE);
        default: return false;
    }
}

// 180188690
bool CStructuredBufferTypeless::Lock(uint32 firstElement, uint32, void** data, LockType::Enum lockType) {
    m_lockType = lockType;
    CRenderStats::Increment(CRenderStats::GetInstance()->unk_c4);
    *data = nullptr;
    switch (lockType) {
        case LockType::Normal:
            m_lockedData.Resize(m_size);
            *data = m_lockedData.Begin() + m_elementSize * firstElement;
            m_lockType = LockType::Normal;
            return true;
        case LockType::ReadOnly:
            CopyResource();
            return Lock(m_stagingBuffer, firstElement, data, D3D11_MAP_READ);
        case LockType::Discard: return Lock(m_buffer, firstElement, data, D3D11_MAP_WRITE_DISCARD);
        case LockType::NoOverwrite: return Lock(m_buffer, firstElement, data, D3D11_MAP_WRITE_NO_OVERWRITE);
        default: return false;
    }
}

// 1801887D0
void CStructuredBufferTypeless::Unlock() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    switch (m_lockType) {
        case LockType::Normal:
            device->_GetD3D11DeviceContext()->UpdateSubresource(m_buffer, 0, nullptr, m_lockedData.Begin(),
                                                                m_lockedData.Size(), 0);
            m_lockedData.Resize(0);  // keeps the memory
            break;
        case LockType::ReadOnly: device->Unmap(m_stagingBuffer, 0); break;
        case LockType::Discard:
        case LockType::NoOverwrite: device->Unmap(m_buffer, 0); break;
        default: break;
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}

// 1801888E0
void CStructuredBufferTypeless::UnMap() { Unlock(); }
}  // namespace Device3D
