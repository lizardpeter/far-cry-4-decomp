#include "code/graphicstoolbox/device3d/vertexdeclaration.h"
#include "code/graphicstoolbox/datablob.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
// VertexDeclarationElement's type, classification and usage in Direct3D's terms.
struct SUsage {  // our name
    const char* m_semantic;
    unsigned char m_index;
};
extern const DXGI_FORMAT D3D11TypeConverter[16] __asm__("D3D11TypeConverter");
extern const int D3D11ClassificationConverter[2] __asm__("D3D11ClassificationConverter");
extern const SUsage D3D11UsageConverter[16] __asm__("D3D11UsageConverter");
const DXGI_FORMAT D3D11TypeConverter[16] = {
    DXGI_FORMAT_R32_FLOAT,
    DXGI_FORMAT_R32G32_FLOAT,
    DXGI_FORMAT_R32G32B32_FLOAT,
    DXGI_FORMAT_R32G32B32A32_FLOAT,
    DXGI_FORMAT_B8G8R8A8_UNORM,
    DXGI_FORMAT_R8G8B8A8_UINT,
    DXGI_FORMAT_R8G8B8A8_UNORM,
    DXGI_FORMAT_R16G16_SINT,
    DXGI_FORMAT_R16G16B16A16_SINT,
    DXGI_FORMAT_R16G16_SNORM,
    DXGI_FORMAT_R16G16B16A16_SNORM,
    DXGI_FORMAT_R16G16_UNORM,
    DXGI_FORMAT_R16G16B16A16_UNORM,
    DXGI_FORMAT_UNKNOWN,
    DXGI_FORMAT_R16G16_FLOAT,
    DXGI_FORMAT_R16G16B16A16_FLOAT,
};
const int D3D11ClassificationConverter[2] = {0, 1};  // D3D11_INPUT_PER_VERTEX_DATA, PER_INSTANCE_DATA
const SUsage D3D11UsageConverter[16] = {
    {"Position", 0}, {"BlendWeight", 0},  {"Normal", 0},   {"Color", 0},    {"Color", 1},    {"Fog", 0},
    {"PSize", 0},    {"BlendIndices", 0}, {"TexCoord", 0}, {"TexCoord", 1}, {"TexCoord", 2}, {"TexCoord", 3},
    {"TexCoord", 4}, {"TexCoord", 5},     {"TexCoord", 6}, {"TexCoord", 7},
};

// 18017BBD0
void CVertexDeclaration::Set(IDeviceObject& device) { device.GetStateCache()->SetInputLayout(m_inputLayout); }

// 18017BAC0  code/platforms/xenon/graphicstoolbox/device3d/vertexdeclarationnative.cpp:130 on the Xbox 360
void CVertexDeclaration::Initialize(const VertexDeclarationElement* const elements, uint32 count, const CDataBlob* shader) {
    D3D11_INPUT_ELEMENT_DESC descs[16];
    for (uint32 i = 0; i < count; ++i) {
        const SUsage& usage = D3D11UsageConverter[static_cast<int>(elements[i].usage)];
        descs[i].SemanticName = usage.m_semantic;
        descs[i].SemanticIndex = usage.m_index;
        descs[i].Format = D3D11TypeConverter[static_cast<int>(elements[i].type)];
        descs[i].InputSlot = elements[i].stream;
        descs[i].AlignedByteOffset = elements[i].offset;
        descs[i].InputSlotClass = D3D11ClassificationConverter[static_cast<int>(elements[i].classification)];
        descs[i].InstanceDataStepRate = elements[i].instanceStepRate;
    }
    ID3D11InputLayout* layout = nullptr;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateInputLayout(descs, count, shader->m_data, shader->m_size,
                                                                          &layout) < 0)
        layout = nullptr;
    m_inputLayout = layout;
}

// 180121100  code/graphicstoolbox/device3d/vertexdeclaration.cpp:10
CVertexDeclaration* CreateVertexDeclaration(const VertexDeclarationElement* const elements, uint32 count,
                                            const CDataBlob* shader) {
    CRenderStats::Increment(CRenderStats::GetInstance()->m_vertexDeclarationCreateCount);
    CVertexDeclaration* declaration = new CVertexDeclaration;
    declaration->CVertexDeclaration::Initialize(elements, count, shader);
    if (!declaration->m_inputLayout) {
        delete declaration;
        return nullptr;
    }
    return declaration;
}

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
