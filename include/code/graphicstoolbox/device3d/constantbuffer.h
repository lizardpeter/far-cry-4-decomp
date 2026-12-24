// CConstantBuffer: a Direct3D constant buffer, rewritten whole. The names of this file and its members are ours.
#pragma once
#include "external/d3d11/d3d11.h"

namespace Device3D {
class IDeviceObject;
}

class CConstantBuffer {
public:
    void* Lock(Device3D::IDeviceObject& device);  // the old contents are gone
    void Unlock(Device3D::IDeviceObject& device);

protected:
    CConstantBuffer(uint32 size);

public:
    uint32 m_size;
    void* unk_8;
    ID3D11Buffer* m_buffer;
    void* unk_18;
};
FC4_SIZE(CConstantBuffer, 0x20);
