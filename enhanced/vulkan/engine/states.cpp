// CRenderStateCacheNative over Vulkan: the state objects of a set of render states. The cache itself is the original's.
// Also COcclusionQuery, and what the frame limiter CGPUTiming asked of Direct3D.
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/device3d/occlusiontest.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderstatecachenative.h"
#include "present/reflex.h"
#include "vulkan/engine/engine.h"

using namespace Device3D;

class CRenderStateCacheVulkan : public CRenderStateCacheNative {
public:
    ID3D11BlendState* BuildBlendStateObject(const CRenderStates& states)
        FC4_VULKAN("?BuildBlendStateObject@CRenderStateCacheNative@@AEAAPEAUID3D11BlendState@@AEBVCRenderStates@@@Z");
    ID3D11DepthStencilState* BuildDepthStencilStateObject(const CRenderStates& states) FC4_VULKAN(
        "?BuildDepthStencilStateObject@CRenderStateCacheNative@@AEAAPEAUID3D11DepthStencilState@@AEBVCRenderStates@@@"
        "Z");
    ID3D11RasterizerState* BuildRasterizerStateObject(const CRenderStates& states) FC4_VULKAN(
        "?BuildRasterizerStateObject@CRenderStateCacheNative@@AEAAPEAUID3D11RasterizerState@@AEBVCRenderStates@@@Z");
};

// D3D11_BLEND. Unset, and the two numbers it leaves out, are 1 as in AlphaBlendFromColorBlend.
static VkBlendFactor Factor(uint64 factor, bool forAlpha) {
    static const unsigned char factors[20] = {
        VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_ZERO,
        VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_SRC_COLOR,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
        VK_BLEND_FACTOR_SRC_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_DST_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,
        VK_BLEND_FACTOR_DST_COLOR,
        VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        VK_BLEND_FACTOR_SRC_ALPHA_SATURATE,
        VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_CONSTANT_COLOR,
        VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR,
        VK_BLEND_FACTOR_SRC1_COLOR,
        VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR,
        VK_BLEND_FACTOR_SRC1_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA,
    };
    const VkBlendFactor of = static_cast<VkBlendFactor>(factor < 20 ? factors[factor] : VK_BLEND_FACTOR_ONE);
    if (!forAlpha)
        return of;
    switch (of) {  // a colour in alpha's place means its alpha
    case VK_BLEND_FACTOR_SRC_COLOR:
        return VK_BLEND_FACTOR_SRC_ALPHA;
    case VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case VK_BLEND_FACTOR_DST_COLOR:
        return VK_BLEND_FACTOR_DST_ALPHA;
    case VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR:
        return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case VK_BLEND_FACTOR_SRC1_COLOR:
        return VK_BLEND_FACTOR_SRC1_ALPHA;
    case VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;
    default:
        return of;
    }
}

// Direct3D numbers operations and comparisons from 1, in the order Vulkan numbers them from 0.
static VkBlendOp Operation(uint64 operation) {
    return operation ? static_cast<VkBlendOp>(operation - 1) : VK_BLEND_OP_ADD;
}
static VkCompareOp Comparison(uint64 comparison) {
    return comparison ? static_cast<VkCompareOp>(comparison - 1) : VK_COMPARE_OP_ALWAYS;
}
static VkStencilOp StencilOperation(uint64 operation) {
    return operation ? static_cast<VkStencilOp>(operation - 1) : VK_STENCIL_OP_KEEP;
}

// 18017BFD0
ID3D11BlendState* CRenderStateCacheVulkan::BuildBlendStateObject(const CRenderStates& states) {
    const uint64 blendStates = 0xfff13c0018full;
    if (!(reinterpret_cast<const uint64&>(states) & blendStates))
        return nullptr;
    const struct {
        uint64 m_source, m_dest, m_operation, m_enabled, m_writes;
    } targets[5] = {
        {states.m_srcBlend0, states.m_destBlend0, states.m_blendOp, states.m_alphaBlendEnable,
         states.m_colorWriteEnable0},
        {states.m_srcBlend1, states.m_destBlend1, states.m_blendOp1, states.m_alphaBlendEnable1,
         states.m_colorWriteEnable1},
        {states.m_srcBlend2, states.m_destBlend2, states.m_blendOp2, states.m_alphaBlendEnable2,
         states.m_colorWriteEnable2},
        {states.m_srcBlend3, states.m_destBlend3, states.m_blendOp3, states.m_alphaBlendEnable3,
         states.m_colorWriteEnable3},
        {states.m_srcBlend4, states.m_destBlend4, states.m_blendOp4, states.m_alphaBlendEnable3,
         states.m_colorWriteEnable4},
    };
    GfxVkBlendState blend = {};
    blend.alphaToCoverage = states.m_alphaToCoverageEnable;
    for (int i = 0; i < 5; ++i) {
        VkPipelineColorBlendAttachmentState& target = blend.targets[i];
        target.colorWriteMask = targets[i].m_writes;  // the same bits
        target.blendEnable = targets[i].m_enabled;
        if (!target.blendEnable)
            continue;  // and one object for all that don't blend
        target.srcColorBlendFactor = Factor(targets[i].m_source, false);
        target.dstColorBlendFactor = Factor(targets[i].m_dest, false);
        target.colorBlendOp = Operation(targets[i].m_operation);
        const bool separate = states.m_separateAlphaBlendEnable;  // otherwise target 0's, for all of them
        target.srcAlphaBlendFactor = Factor(separate ? states.m_srcBlendAlpha : states.m_srcBlend0, true);
        target.dstAlphaBlendFactor = Factor(separate ? states.m_destBlendAlpha : states.m_destBlend0, true);
        target.alphaBlendOp = Operation(separate ? states.m_blendOpAlpha : states.m_blendOp);
    }
    return EngineObject<ID3D11BlendState>(GfxBlendObject_Get(&blend));
}

// 18017C2B0
ID3D11DepthStencilState* CRenderStateCacheVulkan::BuildDepthStencilStateObject(const CRenderStates& states) {
    const uint64 depthStencilStates = 0x1000000ff070ull;
    if (!(reinterpret_cast<const uint64&>(states) & depthStencilStates))
        return nullptr;
    GfxVkDepthStencilState state = {};
    state.depthTest = states.m_zEnable;
    state.depthWrite = states.m_zEnable && states.m_zWriteEnable;
    state.depthCompare = Comparison(states.m_zFunc);
    state.stencilTest = states.m_stencilEnable;
    if (state.stencilTest) {
        state.front.failOp = StencilOperation(states.m_stencilFail);
        state.front.depthFailOp = StencilOperation(states.m_stencilZFail);
        state.front.passOp = StencilOperation(states.m_stencilPass);
        state.front.compareOp = Comparison(states.m_stencilFunc);
        state.front.compareMask = states.m_stencilMask;
        state.front.writeMask = states.m_stencilWriteMask;
        state.back = state.front;
    }
    return EngineObject<ID3D11DepthStencilState>(GfxDepthStencilObject_Get(&state));
}

// 18017C3A0
ID3D11RasterizerState* CRenderStateCacheVulkan::BuildRasterizerStateObject(const CRenderStates& states) {
    const uint64 rasterizerStates = 0xc100800;
    if (!(reinterpret_cast<const uint64&>(states) & rasterizerStates))
        return nullptr;
    GfxVkRasterizerState state = {};
    state.polygonMode = states.m_wireframeEnable ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    state.cullMode = states.m_cullBack    ? VK_CULL_MODE_BACK_BIT
                     : states.m_cullFront ? VK_CULL_MODE_FRONT_BIT
                                          : VK_CULL_MODE_NONE;
    state.depthClip = true;
    state.scissor = states.m_scissorEnable;
    // In steps of the depth buffer, and whole ones as in Direct3D's description
    const double steps = CRenderConfig::GetInstance()->m_use16BitDepth ? 65535.0 : 16777215.0;
    state.depthBias = static_cast<float>(static_cast<int>(states.m_depthBias * steps));
    state.slopeScaledDepthBias = states.m_slopeScaleDepthBias;
    return EngineObject<ID3D11RasterizerState>(GfxRasterizerObject_Get(&state));
}

// ---- occlusion queries ----
class COcclusionQuery {  // src/.../occlusiontestnative.cpp
public:
    bool Begin(IDeviceObject& device, EOcclusionQuery query)
        FC4_VULKAN("?Begin@COcclusionQuery@Device3D@@UEAA_NAEAVIDeviceObject@2@W4EOcclusionQuery@2@@Z");
    void End(IDeviceObject& device, EOcclusionQuery query)
        FC4_VULKAN("?End@COcclusionQuery@Device3D@@UEAAXAEAVIDeviceObject@2@W4EOcclusionQuery@2@@Z");
    bool GetResult(uint32& visiblePixels, bool wait) FC4_VULKAN("?GetResult@COcclusionQuery@Device3D@@UEAA_NAEAK_N@Z");
    bool Initialize() FC4_VULKAN("?Initialize@COcclusionQuery@Device3D@@MEAA_NXZ");

    unsigned char unk_0[0x1c];
    unsigned char m_sampleCount;
    void* m_query;
    bool m_isBegun;
    bool m_isIssued;
};
FC4_OFFSET(COcclusionQuery, m_query, 0x20);
FC4_OFFSET(COcclusionQuery, m_isIssued, 0x29);

// 18017DBA0
bool COcclusionQuery::Initialize() {
    m_query = GfxQueryObject_Create(true);
    if (!m_query)
        VulkanLogError("an occlusion query");
    return m_query != nullptr;
}

// 18017A2C0  A result nobody read is dropped. (Direct3D's version waits for the GPU to finish it first.)
bool COcclusionQuery::Begin(IDeviceObject&, EOcclusionQuery query) {
    if (query == EOcclusionQuery_Use) {
        uint32 visiblePixels = 0;
        return GetResult(visiblePixels, false) ? visiblePixels != 0 : true;
    }
    m_isIssued = false;
    if (!m_isBegun) {
        g_vulkan->device.BeginOcclusion(static_cast<GfxQueryObject*>(m_query)->pool);
        m_sampleCount = static_cast<unsigned char>(CRenderDevice::GetInstance()->GetNumberOfSamples());
        m_isBegun = true;
    }
    return true;
}

// 180178110
void COcclusionQuery::End(IDeviceObject&, EOcclusionQuery query) {
    if (query != EOcclusionQuery_Issue)
        return;
    g_vulkan->device.EndOcclusion();
    static_cast<GfxQueryObject*>(m_query)->point = GfxVk_Point();
    m_isBegun = false;
    m_isIssued = true;
}

// 18017A360
bool COcclusionQuery::GetResult(uint32& visiblePixels, bool wait) {
    if (!m_isIssued) {
        visiblePixels = 0;
        return false;
    }
    const GfxQueryObject* query = static_cast<GfxQueryObject*>(m_query);
    if (wait)
        VulkanWait(query->point);
    else if (!GfxVk_PointReached(query->point))
        return false;
    uint64 samples = 0;
    if (vk.GetQueryPoolResults(gfxVk.device, query->pool, 0, 1, sizeof(samples), &samples, sizeof(samples),
                               VK_QUERY_RESULT_64_BIT) != VK_SUCCESS)
        return false;
    const uint32 count = m_sampleCount ? m_sampleCount : 1;
    visiblePixels = (static_cast<uint32>(samples) + count - 1) / count;
    m_isIssued = false;
    return true;
}

// ---- the frame limiter ----
namespace Gear {
class Event {
public:
    void SetDone();
};
}  // namespace Gear

class CGPUTiming {
public:
    void OnBeginFrame() FC4_VULKAN("?OnBeginFrame@CGPUTiming@@QEAAXXZ");
    void OnPostFlip() FC4_VULKAN("?OnPostFlip@CGPUTiming@@QEAAXXZ");

    unsigned char unk_0[0xd8];
    Gear::Event m_event;
};
FC4_OFFSET(CGPUTiming, m_event, 0xd8);

// 1803EBC10  GPUMaxBufferedFrames has no effect: the device never has more than one frame waiting (GFXVK_FRAMES).
void CGPUTiming::OnBeginFrame() {
    m_event.SetDone();
}

// 1803C6530
void CGPUTiming::OnPostFlip() {}
