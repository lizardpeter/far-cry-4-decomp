// CStructuredBufferTypeless: a buffer shaders index, as structures, as words (raw) or as the arguments of an indirect draw.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/mem/dunianew.h"
#include "code/graphicstoolbox/device3d/device3denum.h"
#include "external/d3d11/d3d11.h"

namespace Device3D {
namespace StructuredBufferCreationType {
enum Enum {  // names ours, from what each bit does
    DYNAMIC = 0x02,
    UNORDERED_ACCESS = 0x04,
    COUNTER = 0x08 | UNORDERED_ACCESS,             // a hidden counter with the unordered access view
    INDIRECT_ARGUMENTS = 0x10 | UNORDERED_ACCESS,  // elements of 4 bytes only
    RAW = 0x40 | UNORDERED_ACCESS,
};
}

class CStructuredBufferTypeless {
public:
    DUNIA_NEW

    __forceinline CStructuredBufferTypeless()
        : m_creationType(static_cast<StructuredBufferCreationType::Enum>(0)),
          m_elementCount(0),
          m_buffer(nullptr),
          m_unorderedAccessView(nullptr),
          m_shaderResourceView(nullptr),
          m_lockType(static_cast<LockType::Enum>(~0)),
          m_stagingBuffer(nullptr) {}

    void Initialize(uint32 elementCount, uint32 elementSize, void* data, StructuredBufferCreationType::Enum creationType);
    // ReadOnly copies the buffer to the staging one and waits for the GPU to finish it.
    bool Lock(uint32 firstElement, uint32 elementCount, void** data, LockType::Enum lockType);
    void Unlock();
    // Lock without that copy, which CopyResource does ahead of time.
    bool Map(uint32 firstElement, void** data, LockType::Enum lockType);
    void UnMap();
    bool CopyResource();
    bool Lock(ID3D11Buffer* buffer, uint32 firstElement, void** data, D3D11_MAP mapType);

    StructuredBufferCreationType::Enum m_creationType;
    uint32 m_elementCount;
    uint32 m_size;
    uint32 m_elementSize;
    ID3D11Buffer* m_buffer;
    ID3D11UnorderedAccessView* m_unorderedAccessView;
    ID3D11ShaderResourceView* m_shaderResourceView;
    LockType::Enum m_lockType;    // ~0 when not locked
    ndVector<char> m_lockedData;  // of a Normal lock
    ID3D11Buffer* m_stagingBuffer;
};
FC4_OFFSET(CStructuredBufferTypeless, m_buffer, 0x10);
FC4_OFFSET(CStructuredBufferTypeless, m_lockType, 0x28);
FC4_OFFSET(CStructuredBufferTypeless, m_stagingBuffer, 0x40);
FC4_SIZE(CStructuredBufferTypeless, 0x48);
}  // namespace Device3D
