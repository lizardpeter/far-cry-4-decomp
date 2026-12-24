// CVertexDeclaration: an input layout.
#pragma once
#include "code/core/mem/dunianew.h"
#include "code/graphicstoolbox/device3d/device3denum.h"
#include "external/d3d11/d3d11.h"

class CDataBlob;

namespace Device3D {
class IDeviceObject;

struct VertexDeclarationElement {
    uint32 stream;
    uint32 offset;
    uint32 type;            // index into D3D11TypeConverter (1825ED520): float3, float2, ...
    uint32 method;
    uint32 usage;           // index into D3D11UsageConverter (1825ED570), the semantic
    uint32 classification;  // 0 per vertex, 1 per instance
    uint32 instanceStepRate;
};
FC4_SIZE(VertexDeclarationElement, 0x1c);

class CVertexDeclaration {
public:
    DUNIA_NEW

    __forceinline CVertexDeclaration() : m_refcount(1), m_inputLayout(nullptr) {}

    virtual void Initialize(const VertexDeclarationElement* const elements, uint32 count, const CDataBlob* shader);
    virtual void Set(IDeviceObject& device);
    virtual void AddRef();
    virtual void Release();
    virtual ~CVertexDeclaration() {}

    uint32 m_refcount;  // not interlocked
    ID3D11InputLayout* m_inputLayout;
};
FC4_SIZE(CVertexDeclaration, 0x18);

// `shader` is the byte code of a vertex shader with that input signature.
CVertexDeclaration* CreateVertexDeclaration(const VertexDeclarationElement* const elements, uint32 count,
                                            const CDataBlob* shader);
}  // namespace Device3D
