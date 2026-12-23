#include "code/platforms/windows/graphicstoolbox/device3d/statecache.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
// 1801782E0
void SStateCache::SetVBFast(IDeviceObject& device, uint32 stream, ID3D11Buffer* buffer, uint32 stride, uint32 offset,
                            bool) {
    if (m_vertexBuffers[stream] != buffer || m_vertexBufferStrides[stream] != stride ||
        m_vertexBufferOffsets[stream] != offset) {
        const unsigned int strides[] = {stride}, offsets[] = {offset};
        device.GetD3D11DeviceContext()->IASetVertexBuffers(stream, 1, &buffer, strides, offsets);
        m_vertexBuffers[stream] = buffer;
        m_vertexBufferStrides[stream] = stride;
        m_vertexBufferOffsets[stream] = offset;
    }
}

// Which of the context's methods serve a stage (ours: the original has specializations inlined).
template <class Shader>
struct SShaderStage;
template <>
struct SShaderStage<ID3D11VertexShader> {
    __forceinline static void SetShaderResources(ID3D11DeviceContext* c, unsigned int first, unsigned int count,
                                                 ID3D11ShaderResourceView* const* views) {
        c->VSSetShaderResources(first, count, views);
    }
    __forceinline static void SetSamplers(ID3D11DeviceContext* c, unsigned int count,
                                          ID3D11SamplerState* const* samplers) {
        c->VSSetSamplers(0, count, samplers);
    }
    __forceinline static void SetConstantBuffers(ID3D11DeviceContext* c, unsigned int count,
                                                 ID3D11Buffer* const* buffers) {
        c->VSSetConstantBuffers(0, count, buffers);
    }
};
template <>
struct SShaderStage<ID3D11GeometryShader> {
    __forceinline static void SetShaderResources(ID3D11DeviceContext* c, unsigned int first, unsigned int count,
                                                 ID3D11ShaderResourceView* const* views) {
        c->GSSetShaderResources(first, count, views);
    }
    __forceinline static void SetSamplers(ID3D11DeviceContext* c, unsigned int count,
                                          ID3D11SamplerState* const* samplers) {
        c->GSSetSamplers(0, count, samplers);
    }
    __forceinline static void SetConstantBuffers(ID3D11DeviceContext* c, unsigned int count,
                                                 ID3D11Buffer* const* buffers) {
        c->GSSetConstantBuffers(0, count, buffers);
    }
};
template <>
struct SShaderStage<ID3D11PixelShader> {
    __forceinline static void SetShaderResources(ID3D11DeviceContext* c, unsigned int first, unsigned int count,
                                                 ID3D11ShaderResourceView* const* views) {
        c->PSSetShaderResources(first, count, views);
    }
    __forceinline static void SetSamplers(ID3D11DeviceContext* c, unsigned int count,
                                          ID3D11SamplerState* const* samplers) {
        c->PSSetSamplers(0, count, samplers);
    }
    __forceinline static void SetConstantBuffers(ID3D11DeviceContext* c, unsigned int count,
                                                 ID3D11Buffer* const* buffers) {
        c->PSSetConstantBuffers(0, count, buffers);
    }
};
template <>
struct SShaderStage<ID3D11ComputeShader> {
    __forceinline static void SetShaderResources(ID3D11DeviceContext* c, unsigned int first, unsigned int count,
                                                 ID3D11ShaderResourceView* const* views) {
        c->CSSetShaderResources(first, count, views);
    }
    __forceinline static void SetSamplers(ID3D11DeviceContext* c, unsigned int count,
                                          ID3D11SamplerState* const* samplers) {
        c->CSSetSamplers(0, count, samplers);
    }
    __forceinline static void SetConstantBuffers(ID3D11DeviceContext* c, unsigned int count,
                                                 ID3D11Buffer* const* buffers) {
        c->CSSetConstantBuffers(0, count, buffers);
    }
};

// 180178B90, 180178C30, 180178CD0
template <class Traits>
void CShaderStatesCache<Traits>::RebindResources(IDeviceObject& device) {
    for (unsigned int first = 0; first < Traits::kResourceViews; ++first) {
        if (!m_shaderResourceViews[first])
            continue;
        unsigned int last = first;
        for (unsigned int i = first + 1; i < Traits::kResourceViews; ++i) {
            if (m_shaderResourceViews[i])
                last = i;
        }
        SShaderStage<typename Traits::ShaderType>::SetShaderResources(device.GetD3D11DeviceContext(), first,
                                                                      last - first + 1, &m_shaderResourceViews[first]);
        return;
    }
}
template void CVertexShaderStatesCache::RebindResources(IDeviceObject& device);
template void CPixelShaderStatesCache::RebindResources(IDeviceObject& device);
template void CGeometryShaderStatesCache::RebindResources(IDeviceObject& device);

// 18017A430
void SStateCache::Commit(IDeviceObject& device) {
    if (m_dirtyInputLayout)
        device.GetD3D11DeviceContext()->IASetInputLayout(m_inputLayout);
    if (m_dirtyPrimitiveTopology)
        device.GetD3D11DeviceContext()->IASetPrimitiveTopology(m_primitiveTopology);
    if (m_dirtyDepthStencilState)
        device.GetD3D11DeviceContext()->OMSetDepthStencilState(m_depthStencilState, m_stencilRef);
    if (m_dirtyBlendState) {
        const float scale = 1.0f / 255.0f;
        const float blendFactor[4] = {(m_blendFactor >> 16 & 0xff) * scale, (m_blendFactor >> 8 & 0xff) * scale,
                                      (m_blendFactor & 0xff) * scale, (m_blendFactor >> 24) * scale};
        device.GetD3D11DeviceContext()->OMSetBlendState(m_blendState, blendFactor, 0xffffffff);
    }
    if (m_dirtyRasterizerState)
        device.GetD3D11DeviceContext()->RSSetState(m_rasterizerState);
    m_dirty = 0;
}

// 18017A590
void SStateCache::CommitRTVDSVVP(IDeviceObject& device) {
    device.GetD3D11DeviceContext()->OMSetRenderTargets(m_renderTargetCount, m_renderTargetViews, m_depthStencilView);

    SPixelShaderExtraData targets;  // the entries past the count, and the padding, aren't initialized
    targets.m_renderTargetCount = m_renderTargetCount;
    memcpy(targets.m_renderTargetViews, m_renderTargetViews,
           m_renderTargetCount * sizeof(targets.m_renderTargetViews[0]));
    targets.m_depthStencilView = m_depthStencilView;
    m_pixelShader.m_extraData = targets;

    device.GetD3D11DeviceContext()->RSSetViewports(5, m_viewports);
}

// 18017A690
void SStateCache::EnterComputeShaderMode(IDeviceObject& device) {
    {
        ID3D11ShaderResourceView* const none[8] = {};
        device.GetD3D11DeviceContext()->VSSetShaderResources(0, 8, none);
    }
    {
        ID3D11ShaderResourceView* const none[16] = {};
        device.GetD3D11DeviceContext()->PSSetShaderResources(0, 16, none);
    }
    {
        ID3D11ShaderResourceView* const none[8] = {};
        device.GetD3D11DeviceContext()->GSSetShaderResources(0, 8, none);
    }
    m_isInComputeShaderMode = true;
}

// 18017CAE0
template <>
void CComputeShaderStatesCache::Commit(IDeviceObject& device) {
    if (m_dirtyUnorderedAccessViews.m_isDirty) {
        const unsigned int first = m_dirtyUnorderedAccessViews.m_first;
        device.GetD3D11DeviceContext()->CSSetUnorderedAccessViews(first, m_dirtyUnorderedAccessViews.m_last - first + 1,
                                                                  &m_unorderedAccessViews[first], nullptr);
    }
    m_dirtyUnorderedAccessViews.Reset();
}

// 18017CB60
template <>
void CPixelShaderStatesCache::Commit(IDeviceObject& device) {
    if (m_dirtyUnorderedAccessViews.m_isDirty) {
        const unsigned int initialCounts[8] = {};
        const unsigned int first = m_dirtyUnorderedAccessViews.m_first;
        device.GetD3D11DeviceContext()->OMSetRenderTargetsAndUnorderedAccessViews(
            D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL, nullptr, nullptr, first,
            m_dirtyUnorderedAccessViews.m_last - first + 1, &m_unorderedAccessViews[first], initialCounts);
    }
    m_dirtyUnorderedAccessViews.Reset();
}

// 18017DBF0
void SStateCache::ExitComputeShaderMode(IDeviceObject& device) {
    memset(m_computeShader.m_shaderResourceViews, 0, sizeof(m_computeShader.m_shaderResourceViews));
    device.GetD3D11DeviceContext()->CSSetShaderResources(0, 8, m_computeShader.m_shaderResourceViews);
    m_computeShader.m_dirtyUnorderedAccessViews.Add(0, 7);
    memset(m_computeShader.m_unorderedAccessViews, 0, sizeof(m_computeShader.m_unorderedAccessViews));
    m_computeShader.Commit(device);

    m_vertexShader.RebindResources(device);
    m_pixelShader.RebindResources(device);
    m_geometryShader.RebindResources(device);
    m_isInComputeShaderMode = false;
}

template <class Traits>
__forceinline void CShaderStatesCache<Traits>::Clear() {
    m_shader = nullptr;
    memset(m_shaderResourceViews, 0, sizeof(m_shaderResourceViews));
    memset(m_constantBuffers, 0, sizeof(m_constantBuffers));
    memset(m_samplers, 0, sizeof(m_samplers));
    if (Traits::kUnorderedAccessViews)
        memset(m_unorderedAccessViews, 0, sizeof(m_unorderedAccessViews));
}

// 18017F5C0
void SStateCache::NoCommitDefaultState() {
    memset(m_viewports, 0, sizeof(m_viewports));
    m_vertexShader.Clear();
    m_vertexShader.m_dirtyUnorderedAccessViews.Reset();
    m_hullShader.Clear();
    m_hullShader.m_dirtyUnorderedAccessViews.Reset();
    m_domainShader.Clear();
    m_domainShader.m_dirtyUnorderedAccessViews.Reset();
    m_pixelShader.Clear();
    m_pixelShader.m_dirtyUnorderedAccessViews.Reset();
    m_computeShader.Clear();
    m_computeShader.m_dirtyUnorderedAccessViews.Reset();
    ClearFixedFunction();
    m_renderTargetCount = 0;
    unk_994 = 0;
    m_dirty = 0;
    m_isInComputeShaderMode = false;
}

// 18017FAC0, 18017FC00, 18017FD30, 18017FE30
template <class Traits>
void CShaderStatesCache<Traits>::CommitDefaultState(IDeviceObject& device) {
    using Stage = SShaderStage<typename Traits::ShaderType>;
    Clear();
    if constexpr (Traits::kUnorderedAccessViews != 0) {
        m_dirtyUnorderedAccessViews.SetAll();
        Commit(device);
    } else {
        m_dirtyUnorderedAccessViews.Reset();
    }
    Stage::SetShaderResources(device.GetD3D11DeviceContext(), 0, Traits::kResourceViews, m_shaderResourceViews);
    Stage::SetSamplers(device.GetD3D11DeviceContext(), Traits::kSamplers, m_samplers);
    Stage::SetConstantBuffers(device.GetD3D11DeviceContext(), Traits::kConstantBuffers, m_constantBuffers);
}
template void CVertexShaderStatesCache::CommitDefaultState(IDeviceObject& device);
template void CPixelShaderStatesCache::CommitDefaultState(IDeviceObject& device);
template void CGeometryShaderStatesCache::CommitDefaultState(IDeviceObject& device);
template void CComputeShaderStatesCache::CommitDefaultState(IDeviceObject& device);

__forceinline void SStateCache::ClearFixedFunction() {
    m_depthStencilView = nullptr;
    m_inputLayout = nullptr;
    m_indexBuffer = nullptr;
    m_rasterizerState = nullptr;
    m_depthStencilState = nullptr;
    m_blendState = nullptr;
    m_primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    m_stencilRef = 0;
    m_blendFactor = 0;
    memset(m_renderTargetViews, 0, sizeof(m_renderTargetViews));
    memset(m_vertexBuffers, 0, sizeof(m_vertexBuffers));
    memset(m_vertexBufferStrides, 0, sizeof(m_vertexBufferStrides));
    memset(m_vertexBufferOffsets, 0, sizeof(m_vertexBufferOffsets));
}

// 180180C30
void SStateCache::CommitDefaultState(IDeviceObject& device) {
    // The shaders themselves stay bound, and so do the hull and domain stages, whole.
    m_vertexShader.CommitDefaultState(device);
    m_pixelShader.CommitDefaultState(device);
    m_geometryShader.CommitDefaultState(device);
    m_computeShader.CommitDefaultState(device);
    ClearFixedFunction();
    m_renderTargetCount = 5;
    m_dirty = 0xff;
    Commit(device);
    device.GetD3D11DeviceContext()->IASetIndexBuffer(nullptr, DXGI_FORMAT_R16_UINT, 0);
    device.GetD3D11DeviceContext()->IASetVertexBuffers(0, 4, m_vertexBuffers, m_vertexBufferStrides,
                                                       m_vertexBufferOffsets);
    m_renderTargetCount = 0;  // the targets aren't unbound: the next CommitRTVDSVVP replaces them
    unk_994 = 0;
}
}  // namespace Device3D
