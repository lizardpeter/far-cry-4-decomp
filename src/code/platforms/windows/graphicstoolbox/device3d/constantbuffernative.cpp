#include "code/graphicstoolbox/device3d/constantbuffer.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

// 18011F440
void* CConstantBuffer::Lock(Device3D::IDeviceObject& device) {
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (device.GetD3D11DeviceContext()->Map(m_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped) < 0)
        return nullptr;
    return mapped.pData;
}

// 18011F4A0
void CConstantBuffer::Unlock(Device3D::IDeviceObject& device) { device.GetD3D11DeviceContext()->Unmap(m_buffer, 0); }

// 180120130
CConstantBuffer::CConstantBuffer(uint32 size) : m_size(size), unk_8(nullptr), unk_18(nullptr) {
    D3D11_BUFFER_DESC desc;
    desc.ByteWidth = size;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    desc.MiscFlags = 0;
    if (Device3D::CRenderDevice::GetInstance()->GetD3D11Device()->CreateBuffer(&desc, nullptr, &m_buffer) < 0)
        m_buffer = nullptr;
}
