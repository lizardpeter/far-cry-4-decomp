// SStateCache: what is bound to the context. Binding goes through it so that what is bound already isn't bound again,
// and input layout, topology, blend, depth-stencil and rasterizer states wait for Commit, just before a draw.
//
// The Direct3D 11 layer has no source paths in the original's MAP: this file's and its neighbours' names are ours.
#pragma once
#include "code/graphicstoolbox/device3d/device3d.h"

namespace Device3D {
// One shader stage: its shader type, how many resource views, constant buffers, samplers and unordered access views it
// tracks, and what else it keeps.
template <class Shader, int ResourceViews, int ConstantBuffers, int Samplers, int UnorderedAccessViews, class Extra>
struct SShaderStatesTraits {
    using ShaderType = Shader;
    using ExtraData = Extra;
    enum {
        kResourceViews = ResourceViews,
        kConstantBuffers = ConstantBuffers,
        kSamplers = Samplers,
        kUnorderedAccessViews = UnorderedAccessViews,
    };
};

// The render targets as the pixel shader stage sees them: setting its UAVs sets them too.
struct SPixelShaderExtraData {
    unsigned int m_renderTargetCount;
    ID3D11RenderTargetView* m_renderTargetViews[5];
    ID3D11DepthStencilView* m_depthStencilView;
};
FC4_SIZE(SPixelShaderExtraData, 0x38);

// The slots changed since the last commit. Empty: first 7, last 0.
struct SDirtyRange {  // our name
    unsigned char m_first : 3;
    unsigned char m_last : 3;
    unsigned char unk_0 : 2;
    unsigned char m_isDirty : 1;
    unsigned char unk_1 : 7;

    __forceinline void Reset() {
        *reinterpret_cast<unsigned short*>(this) = 7;
    }
    __forceinline void SetAll() {  // the unnamed bits too
        *reinterpret_cast<unsigned short*>(this) = 0xff38;
    }
    __forceinline void Add(unsigned int first, unsigned int last) {
        m_first = first < m_first ? first : m_first;
        m_last = last > m_last ? last : m_last;
        m_isDirty = 1;
    }
};
FC4_SIZE(SDirtyRange, 2);

template <class Traits> class CShaderStatesCache {
public:
    // Binds every resource view again, from the first to the last that isn't null.
    void RebindResources(IDeviceObject& device);
    void Commit(IDeviceObject& device);  // the unordered access views

private:
    friend struct SStateCache;
    void CommitDefaultState(IDeviceObject& device);
    void Clear();  // our name; inline

public:
    typename Traits::ShaderType* m_shader;
    ID3D11ShaderResourceView* m_shaderResourceViews[Traits::kResourceViews];
    ID3D11Buffer* m_constantBuffers[Traits::kConstantBuffers];
    ID3D11SamplerState* m_samplers[Traits::kSamplers];
    ID3D11UnorderedAccessView* m_unorderedAccessViews[Traits::kUnorderedAccessViews];
    typename Traits::ExtraData m_extraData;
    SDirtyRange m_dirtyUnorderedAccessViews;
};

using CVertexShaderStatesCache = CShaderStatesCache<SShaderStatesTraits<ID3D11VertexShader, 8, 14, 16, 0, int>>;
using CPixelShaderStatesCache =
    CShaderStatesCache<SShaderStatesTraits<ID3D11PixelShader, 16, 14, 16, 8, SPixelShaderExtraData>>;
using CGeometryShaderStatesCache = CShaderStatesCache<SShaderStatesTraits<ID3D11GeometryShader, 8, 14, 16, 0, int>>;
using CHullShaderStatesCache = CShaderStatesCache<SShaderStatesTraits<ID3D11HullShader, 8, 14, 16, 0, int>>;
using CDomainShaderStatesCache = CShaderStatesCache<SShaderStatesTraits<ID3D11DomainShader, 8, 14, 16, 0, int>>;
using CComputeShaderStatesCache = CShaderStatesCache<SShaderStatesTraits<ID3D11ComputeShader, 8, 14, 16, 8, int>>;
FC4_SIZE(CVertexShaderStatesCache, 0x140);
FC4_SIZE(CPixelShaderStatesCache, 0x1f8);
FC4_SIZE(CComputeShaderStatesCache, 0x180);
FC4_OFFSET(CPixelShaderStatesCache, m_extraData, 0x1b8);
FC4_OFFSET(CPixelShaderStatesCache, m_dirtyUnorderedAccessViews, 0x1f0);
FC4_OFFSET(CComputeShaderStatesCache, m_dirtyUnorderedAccessViews, 0x17c);

struct SStateCache {
    // Everything unbound, in the cache only (the constructor) or on the context too.
    void NoCommitDefaultState();
    void CommitDefaultState(IDeviceObject& device);

    void Commit(IDeviceObject& device);
    void CommitRTVDSVVP(IDeviceObject& device);
    // Compute shaders run with no resource views on the other stages: Enter unbinds them on the context and Exit binds
    // what the cache still remembers.
    void EnterComputeShaderMode(IDeviceObject& device);
    void ExitComputeShaderMode(IDeviceObject& device);
    void SetVBFast(IDeviceObject& device, uint32 stream, ID3D11Buffer* buffer, uint32 stride, uint32 offset, bool unused);

    // The original inlines these (our names).
    __forceinline void SetInputLayout(ID3D11InputLayout* layout) {
        m_dirtyInputLayout |= m_inputLayout != layout;
        m_inputLayout = layout;
    }
    __forceinline void SetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY topology) {
        m_dirtyPrimitiveTopology |= m_primitiveTopology != topology;
        m_primitiveTopology = topology;
    }
    __forceinline void SetRasterizerState(ID3D11RasterizerState* state) {
        m_dirtyRasterizerState |= m_rasterizerState != state;
        m_rasterizerState = state;
    }
    __forceinline void SetDepthStencilState(ID3D11DepthStencilState* state) {
        m_dirtyDepthStencilState |= m_depthStencilState != state;
        m_depthStencilState = state;
    }
    __forceinline void SetStencilRef(uint32 stencilRef) {
        m_dirtyDepthStencilState |= m_stencilRef != stencilRef;
        m_stencilRef = stencilRef;
    }
    __forceinline void SetBlendState(ID3D11BlendState* state) {
        m_dirtyBlendState |= m_blendState != state;
        m_blendState = state;
    }
    __forceinline void SetBlendFactor(uint32 blendFactor) {
        m_dirtyBlendState |= m_blendFactor != blendFactor;
        m_blendFactor = blendFactor;
    }
    __forceinline void SetRenderTargetView(unsigned int index, ID3D11RenderTargetView* view) {
        m_renderTargetCount = m_renderTargetCount > static_cast<unsigned char>(index + 1) ? m_renderTargetCount : index + 1;
        m_renderTargetViews[index] = view;
    }
    __forceinline void SetViewport(unsigned int index, const D3D11_VIEWPORT& viewport) { m_viewports[index] = viewport; }

    void ClearFixedFunction();  // our name; inline: all but the stages and the viewports

    CVertexShaderStatesCache m_vertexShader;
    CPixelShaderStatesCache m_pixelShader;
    CGeometryShaderStatesCache m_geometryShader;
    CHullShaderStatesCache m_hullShader;
    CDomainShaderStatesCache m_domainShader;
    CComputeShaderStatesCache m_computeShader;

    ID3D11RenderTargetView* m_renderTargetViews[5];
    ID3D11DepthStencilView* m_depthStencilView;
    ID3D11InputLayout* m_inputLayout;
    ID3D11Buffer* m_indexBuffer;
    ID3D11RasterizerState* m_rasterizerState;
    ID3D11DepthStencilState* m_depthStencilState;
    ID3D11BlendState* m_blendState;
    ID3D11Buffer* m_vertexBuffers[4];
    unsigned int m_vertexBufferStrides[4];
    unsigned int m_vertexBufferOffsets[4];
    D3D11_VIEWPORT m_viewports[5];
    D3D11_PRIMITIVE_TOPOLOGY m_primitiveTopology;
    uint32 m_stencilRef;
    uint32 m_blendFactor;  // 0xAARRGGBB
    unsigned char m_renderTargetCount : 4;
    unsigned char unk_994 : 4;
    union {
        unsigned char m_dirty;
        struct {
            unsigned char m_dirtyInputLayout : 1;
            unsigned char m_dirtyPrimitiveTopology : 1;
            unsigned char m_dirtyRasterizerState : 1;
            unsigned char m_dirtyDepthStencilState : 1;  // or the stencil reference
            unsigned char m_dirtyBlendState : 1;         // or the blend factor
        };
    };
    bool m_isInComputeShaderMode;
};
FC4_OFFSET(SStateCache, m_pixelShader, 0x140);
FC4_OFFSET(SStateCache, m_geometryShader, 0x338);
FC4_OFFSET(SStateCache, m_computeShader, 0x6f8);
FC4_OFFSET(SStateCache, m_renderTargetViews, 0x878);
FC4_OFFSET(SStateCache, m_inputLayout, 0x8a8);
FC4_OFFSET(SStateCache, m_blendState, 0x8c8);
FC4_OFFSET(SStateCache, m_vertexBufferStrides, 0x8f0);
FC4_OFFSET(SStateCache, m_viewports, 0x910);
FC4_OFFSET(SStateCache, m_primitiveTopology, 0x988);
FC4_OFFSET(SStateCache, m_dirty, 0x995);
FC4_SIZE(SStateCache, 0x998);
template <> void CComputeShaderStatesCache::Commit(IDeviceObject& device);
template <> void CPixelShaderStatesCache::Commit(IDeviceObject& device);
}  // namespace Device3D
