#include "code/platforms/windows/graphicstoolbox/device3d/renderstatecachenative.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace {
// The factor for alpha that goes with one for colour, by D3D11_BLEND: there is no colour in alpha to multiply by.
extern D3D11_BLEND AlphaBlendFromColorBlend[20] __asm__("?AlphaBlendFromColorBlend@?A0xd3245509@@3PAW4D3D11_BLEND@@A");
D3D11_BLEND AlphaBlendFromColorBlend[20] = {
    D3D11_BLEND_ONE,             // 0: unset
    D3D11_BLEND_ZERO,            // D3D11_BLEND_ZERO
    D3D11_BLEND_ONE,             // D3D11_BLEND_ONE
    D3D11_BLEND_SRC_ALPHA,       // D3D11_BLEND_SRC_COLOR
    D3D11_BLEND_INV_SRC_ALPHA,   // D3D11_BLEND_INV_SRC_COLOR
    D3D11_BLEND_SRC_ALPHA,       // D3D11_BLEND_SRC_ALPHA
    D3D11_BLEND_INV_SRC_ALPHA,   // D3D11_BLEND_INV_SRC_ALPHA
    D3D11_BLEND_DEST_ALPHA,      // D3D11_BLEND_DEST_ALPHA
    D3D11_BLEND_INV_DEST_ALPHA,  // D3D11_BLEND_INV_DEST_ALPHA
    D3D11_BLEND_DEST_ALPHA,      // D3D11_BLEND_DEST_COLOR
    D3D11_BLEND_INV_DEST_ALPHA,  // D3D11_BLEND_INV_DEST_COLOR
    D3D11_BLEND_SRC_ALPHA_SAT,   // D3D11_BLEND_SRC_ALPHA_SAT
    D3D11_BLEND_ONE,             // 12 and 13: no such factor
    D3D11_BLEND_ONE,
    D3D11_BLEND_BLEND_FACTOR,      // D3D11_BLEND_BLEND_FACTOR
    D3D11_BLEND_INV_BLEND_FACTOR,  // D3D11_BLEND_INV_BLEND_FACTOR
    D3D11_BLEND_SRC1_ALPHA,        // D3D11_BLEND_SRC1_COLOR
    D3D11_BLEND_INV_SRC1_ALPHA,    // D3D11_BLEND_INV_SRC1_COLOR
    D3D11_BLEND_SRC1_ALPHA,        // D3D11_BLEND_SRC1_ALPHA
    D3D11_BLEND_INV_SRC1_ALPHA,    // D3D11_BLEND_INV_SRC1_ALPHA
};
}  // namespace

static __forceinline D3D11_BLEND Blend(uint64 value) { return static_cast<D3D11_BLEND>(value); }

// 180178F60
CRenderStatesNativeObjects::~CRenderStatesNativeObjects() {
    m_blendState.Release();
    m_depthStencilState.Release();
    m_rasterizerState.Release();
}

// 18017BF30
CRenderStatesNativeObjects& CRenderStatesNativeObjects::operator=(const CRenderStatesNativeObjects& other) {
    m_blendState = other.m_blendState;
    m_depthStencilState = other.m_depthStencilState;
    m_rasterizerState = other.m_rasterizerState;
    return *this;
}

// 18017BFD0
ID3D11BlendState* CRenderStateCacheNative::BuildBlendStateObject(const CRenderStates& states) {
    const uint64 blendStates = 0xfff13c0018full;  // of the first 64 bits, the ones this object is made from
    if (!(reinterpret_cast<const uint64&>(states) & blendStates))
        return nullptr;

    D3D11_BLEND_DESC desc;
    desc.AlphaToCoverageEnable = states.m_alphaToCoverageEnable;
    desc.IndependentBlendEnable = 1;
    for (int i = 0; i < 8; ++i) {
        D3D11_RENDER_TARGET_BLEND_DESC& target = desc.RenderTarget[i];
        switch (i) {
            case 1:
                target.SrcBlend = Blend(states.m_srcBlend1);
                target.DestBlend = Blend(states.m_destBlend1);
                target.BlendOp = states.m_blendOp1;
                break;
            case 2:
                target.SrcBlend = Blend(states.m_srcBlend2);
                target.DestBlend = Blend(states.m_destBlend2);
                target.BlendOp = states.m_blendOp2;
                break;
            case 3:
                target.SrcBlend = Blend(states.m_srcBlend3);
                target.DestBlend = Blend(states.m_destBlend3);
                target.BlendOp = states.m_blendOp3;
                break;
            case 4:
                target.SrcBlend = Blend(states.m_srcBlend4);
                target.DestBlend = Blend(states.m_destBlend4);
                target.BlendOp = states.m_blendOp4;
                break;
            default:
                target.SrcBlend = Blend(states.m_srcBlend0);
                target.DestBlend = Blend(states.m_destBlend0);
                target.BlendOp = states.m_blendOp;
                break;
        }
        if (states.m_separateAlphaBlendEnable) {
            target.SrcBlendAlpha = Blend(states.m_srcBlendAlpha);
            target.DestBlendAlpha = Blend(states.m_destBlendAlpha);
            target.BlendOpAlpha = states.m_blendOpAlpha;
        } else {  // target 0's for all of them
            target.SrcBlendAlpha = AlphaBlendFromColorBlend[states.m_srcBlend0];
            target.DestBlendAlpha = AlphaBlendFromColorBlend[states.m_destBlend0];
            target.BlendOpAlpha = states.m_blendOp;
        }
    }
    desc.RenderTarget[0].BlendEnable = states.m_alphaBlendEnable;
    desc.RenderTarget[1].BlendEnable = states.m_alphaBlendEnable1;
    desc.RenderTarget[2].BlendEnable = states.m_alphaBlendEnable2;
    desc.RenderTarget[3].BlendEnable = states.m_alphaBlendEnable3;
    desc.RenderTarget[4].BlendEnable = states.m_alphaBlendEnable3;
    // The game never binds these: whether blending was set, not whether it is on
    desc.RenderTarget[5].BlendEnable = states.m_validStates & CRenderStates::AlphaBlendEnable;
    desc.RenderTarget[6].BlendEnable = states.m_validStates & CRenderStates::AlphaBlendEnable;
    desc.RenderTarget[7].BlendEnable = states.m_validStates & CRenderStates::AlphaBlendEnable;
    desc.RenderTarget[0].RenderTargetWriteMask = states.m_colorWriteEnable0;
    desc.RenderTarget[1].RenderTargetWriteMask = states.m_colorWriteEnable1;
    desc.RenderTarget[2].RenderTargetWriteMask = states.m_colorWriteEnable2;
    desc.RenderTarget[3].RenderTargetWriteMask = states.m_colorWriteEnable3;
    desc.RenderTarget[4].RenderTargetWriteMask = states.m_colorWriteEnable4;
    desc.RenderTarget[5].RenderTargetWriteMask = 0xf;
    desc.RenderTarget[6].RenderTargetWriteMask = 0xf;
    desc.RenderTarget[7].RenderTargetWriteMask = 0xf;
    ID3D11BlendState* state = nullptr;
    Device3D::CRenderDevice::GetInstance()->GetD3D11Device()->CreateBlendState(&desc, &state);
    return state;
}

// 18017C2B0
ID3D11DepthStencilState* CRenderStateCacheNative::BuildDepthStencilStateObject(const CRenderStates& states) {
    const uint64 depthStencilStates = 0x1000000ff070ull;
    ID3D11DepthStencilState* state = nullptr;
    if (!(reinterpret_cast<const uint64&>(states) & depthStencilStates))
        return nullptr;

    D3D11_DEPTH_STENCIL_DESC desc;
    desc.DepthEnable = states.m_zEnable;
    desc.DepthWriteMask = states.m_zWriteEnable;
    desc.DepthFunc = states.m_zFunc;
    desc.StencilEnable = states.m_stencilEnable;
    desc.StencilReadMask = states.m_stencilMask;
    desc.StencilWriteMask = states.m_stencilWriteMask;
    desc.FrontFace.StencilFailOp = states.m_stencilFail;
    desc.FrontFace.StencilDepthFailOp = states.m_stencilZFail;
    desc.FrontFace.StencilPassOp = states.m_stencilPass;
    desc.FrontFace.StencilFunc = states.m_stencilFunc;
    desc.BackFace = desc.FrontFace;
    Device3D::CRenderDevice::GetInstance()->GetD3D11Device()->CreateDepthStencilState(&desc, &state);
    return state;
}

// 18017C3A0
ID3D11RasterizerState* CRenderStateCacheNative::BuildRasterizerStateObject(const CRenderStates& states) {
    const uint64 rasterizerStates = 0xc100800;
    ID3D11RasterizerState* state = nullptr;
    if (!(reinterpret_cast<const uint64&>(states) & rasterizerStates))
        return nullptr;

    D3D11_RASTERIZER_DESC desc;
    desc.FillMode = states.m_wireframeEnable ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
    desc.CullMode = states.m_cullBack ? D3D11_CULL_BACK : states.m_cullFront ? D3D11_CULL_FRONT : D3D11_CULL_NONE;
    desc.FrontCounterClockwise = 0;
    desc.DepthBiasClamp = 0.0f;
    desc.DepthClipEnable = 1;
    desc.ScissorEnable = states.m_scissorEnable;
    desc.MultisampleEnable = states.m_multisampleEnable;
    desc.AntialiasedLineEnable = 0;
    const double depthSteps = CRenderConfig::GetInstance()->m_use16BitDepth ? 65535.0 : 16777215.0;
    desc.DepthBias = static_cast<int>(states.m_depthBias * depthSteps);
    desc.SlopeScaledDepthBias = states.m_slopeScaleDepthBias;
    Device3D::CRenderDevice::GetInstance()->GetD3D11Device()->CreateRasterizerState(&desc, &state);
    return state;
}

// 18018A7B0
const CRenderStatesNativeObjects& CRenderStateCacheNative::GetRenderStatesNative(uint64 id, const CRenderStates& states) {
    const auto* known = m_nativeObjects.Find(id);
    if (known != m_nativeObjects.End())
        return known->second;

    // Each object has a reference too many: the one it was made with is never given back
    com_ptr<ID3D11BlendState> blendState;
    com_ptr<ID3D11DepthStencilState> depthStencilState;
    com_ptr<ID3D11RasterizerState> rasterizerState;
    blendState = BuildBlendStateObject(states);
    depthStencilState = BuildDepthStencilStateObject(states);
    rasterizerState = BuildRasterizerStateObject(states);
    CRenderStatesNativeObjects objects;
    objects.m_blendState = blendState;
    objects.m_depthStencilState = depthStencilState;
    objects.m_rasterizerState = rasterizerState;
    m_nativeObjects[id] = objects;
    return m_nativeObjects.Find(id)->second;
}
