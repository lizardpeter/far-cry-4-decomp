// The shader framework over Vulkan: C*ShaderData (a shader's byte code and what it reads), CShaderHandler (a pair of
// them in use) and CSamplerStateQualityLevel. How a shader's constants, textures and samplers are found by name stays
// the original's (CShaderData::ExtractParameterRequirements, through D3DReflect, which needs no device).
//
// Offsets into the engine's classes are from the original's code; the classes aren't reconstructed yet.
#include "vulkan/engine/engine.h"

using namespace Device3D;

class IShaderParameterProvider;
class CRenderStatesStack;
class CRenderStateManager;
class CSamplerState;

// Original functions and data, by name
void ExtractParameterRequirements(void* shaderData, void* requirements, const unsigned long* code, unsigned int size) __asm__(
    "?ExtractParameterRequirements@CShaderData@@IEAAXAEAUParameterRequirements@CShaderDataBase@@PEBKI@Z");
void ExtractVertexRequirements(void* vertexShaderData, const void* code,
                               unsigned int size) __asm__("?ExtractVertexRequirements@CVertexShaderData@@IEAAXPEBXI@Z");
void PushRenderStates(CRenderStatesStack* stack, uint32 id, const CRenderStateManager* manager) __asm__(
    "?Push@CRenderStatesStack@@QEAAXKAEBVCRenderStateManager@@@Z");
void UpdateConstantBuffer(const IShaderParameterProvider* provider, IDeviceObject* device) __asm__(
    "?UpdateConstantBuffer@IShaderParameterProvider@@IEBAXAEAVIDeviceObject@Device3D@@@Z");
void GetThreadGroupSize(const void* computeShaderData, uint32 x, uint32 y, uint32 z, uint32& groupsX, uint32& groupsY,
                        uint32& groupsZ) __asm__("?GetThreadGroupSize@@YAXPEBVCComputeShaderData@@KKKAEAK11@Z");
uint32 GetInputSignatureIndex(void* manager, const void* signature,
                              uint32 size) __asm__("?GetInputSignatureIndex@CVertexDeclarationManager@@QEAAKPEBXK@Z");
FC4_EXTERN void* s_vertexDeclarationManager __asm__("?ms_instance@CVertexDeclarationManager@@1PEAV1@EA");

struct ID3DBlob : IUnknown {
    virtual void* GetBufferPointer() = 0;
    virtual uint64 GetBufferSize() = 0;
};
extern "C" __declspec(dllimport) HRESULT D3DGetInputSignatureBlob(const void* code, uint64 size, ID3DBlob** signature);

// ---- shader data ----
class CShaderDataVulkan {  // any stage's: the shader object is at the same place in all three
public:
    void InitializeVertex(const unsigned long* code, unsigned int size)
        FC4_VULKAN("?Initialize@CVertexShaderData@@QEAAXPEBKI@Z");
    void InitializePixel(const unsigned long* code, unsigned int size)
        FC4_VULKAN("?Initialize@CPixelShaderData@@QEAAXPEBKI@Z");
    void InitializeCompute(const unsigned long* code, unsigned int size)
        FC4_VULKAN("?Initialize@CComputeShaderData@@QEAAXPEBKI@Z");

    void* m_vtable;
    unsigned char m_data[0xf8];  // CShaderData
    GfxObject* m_shader;
    // of a vertex shader only
    unsigned char m_vertexRequirements[0x10];
    void* m_code;  // kept for vertex declarations
    uint32 m_codeSize;
    bool m_ownsCode;
    uint32 m_inputSignature;

private:
    void Make(GfxVkStage stage, const unsigned long* code, unsigned int size);
};
FC4_OFFSET(CShaderDataVulkan, m_shader, 0x100);
FC4_OFFSET(CShaderDataVulkan, m_code, 0x118);
FC4_OFFSET(CShaderDataVulkan, m_ownsCode, 0x124);
FC4_OFFSET(CShaderDataVulkan, m_inputSignature, 0x128);

void CShaderDataVulkan::Make(GfxVkStage stage, const unsigned long* code, unsigned int size) {
    ExtractParameterRequirements(m_data, m_data, code, size);
    m_shader = GfxShaderObject_Get(stage, code, size);
    if (!m_shader)
        VulkanLogError("a shader");
}

// 1801918D0
void CShaderDataVulkan::InitializeVertex(const unsigned long* code, unsigned int size) {
    if (!code)
        return;
    m_code = CMemMng::NMalloc(size, 0);
    m_codeSize = size;
    m_ownsCode = true;
    memcpy(m_code, code, size);
    Make(GFXVK_VS, code, size);
    ExtractVertexRequirements(this, code, size);
    ID3DBlob* signature = nullptr;
    if (D3DGetInputSignatureBlob(code, size, &signature) < 0 || !signature)
        return;
    m_inputSignature = GetInputSignatureIndex(s_vertexDeclarationManager, signature->GetBufferPointer(),
                                              static_cast<uint32>(signature->GetBufferSize()));
    signature->Release();
}

// 180191A50
void CShaderDataVulkan::InitializePixel(const unsigned long* code, unsigned int size) {
    if (code)
        Make(GFXVK_PS, code, size);
}

// 180191AC0
void CShaderDataVulkan::InitializeCompute(const unsigned long* code, unsigned int size) {
    if (code)
        Make(GFXVK_CS, code, size);
}

// ---- samplers ----
class CSamplerStateLevelVulkan {  // CSamplerStateQualityLevel
public:
    void Lock() FC4_VULKAN("?Lock@CSamplerStateQualityLevel@@UEAAXXZ");

    void* m_vtable;
    bool m_isLocked;
    GfxSamplerObject* m_sampler;
    uint32 m_addressU, m_addressV, m_addressW;     // D3D11_TEXTURE_ADDRESS_MODE
    uint32 m_borderColor;                          // 0xAARRGGBB
    uint32 m_magFilter, m_minFilter, m_mipFilter;  // 1 nearest, 2 linear, 3 anisotropic
    float m_mipBias, m_minLevel, m_maxLevel;
    uint32 m_maxAnisotropy;
    bool m_compares;
    uint32 m_comparison;  // D3D11_COMPARISON_FUNC
};
FC4_OFFSET(CSamplerStateLevelVulkan, m_sampler, 0x10);
FC4_OFFSET(CSamplerStateLevelVulkan, m_minFilter, 0x2c);
FC4_OFFSET(CSamplerStateLevelVulkan, m_maxAnisotropy, 0x40);
FC4_OFFSET(CSamplerStateLevelVulkan, m_comparison, 0x48);

// 18017C760
void CSamplerStateLevelVulkan::Lock() {
    if (!CRenderDevice::GetInstance())
        return;
    VkSamplerCreateInfo info = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    const bool isAnisotropic = m_minFilter == 3 || m_magFilter == 3 || m_mipFilter == 3;
    info.minFilter = isAnisotropic || m_minFilter != 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.magFilter = isAnisotropic || m_magFilter != 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.mipmapMode =
        isAnisotropic || m_mipFilter != 1 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    const VkSamplerAddressMode modes[] = {
        VK_SAMPLER_ADDRESS_MODE_REPEAT,          VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE};
    info.addressModeU = modes[m_addressU < 6 ? m_addressU : 0];
    info.addressModeV = modes[m_addressV < 6 ? m_addressV : 0];
    info.addressModeW = modes[m_addressW < 6 ? m_addressW : 0];
    info.mipLodBias = m_mipBias;
    info.anisotropyEnable = isAnisotropic && m_maxAnisotropy > 1 && gfxVk.enabled.samplerAnisotropy;
    info.maxAnisotropy = info.anisotropyEnable ? static_cast<float>(m_maxAnisotropy) : 1.0f;
    info.compareEnable = m_compares;
    info.compareOp = m_compares && m_comparison ? static_cast<VkCompareOp>(m_comparison - 1) : VK_COMPARE_OP_NEVER;
    info.minLod = m_minLevel;
    info.maxLod = m_maxLevel;
    // Vulkan has three colours for what is outside; others need an extension
    const bool isOpaque = m_borderColor >> 31, isWhite = m_borderColor >> 7 & 1;
    info.borderColor = !isOpaque ? VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK
                       : isWhite ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE
                                 : VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    const bool usesBorder = m_addressU == 4 || m_addressV == 4 || m_addressW == 4;
    if (usesBorder && m_borderColor != 0 && m_borderColor != 0xff000000 && m_borderColor != 0xffffffff)
        EnhancedLog("Vulkan: a border colour that is only approximated:", m_borderColor);
    m_sampler = GfxSamplerObject_Create(&info);
    if (!m_sampler)
        VulkanLogError("a sampler");
    m_isLocked = true;
}

// ---- shaders in use ----
class CShaderHandlerVulkan {
public:
    unsigned int Begin(IDeviceObject& device, bool ignorePixelShader, CRenderStatesStack& states,
                       const CRenderStateManager& manager) const
        FC4_VULKAN(
            "?Begin@CShaderHandler@@QEBAIAEAVIDeviceObject@Device3D@@_NAEAVCRenderStatesStack@@AEBVCRenderStateManager@"
            "@@Z");
    void BeginComputeShader(IDeviceObject& device) const
        FC4_VULKAN("?BeginComputeShader@CShaderHandler@@QEBAXAEAVIDeviceObject@Device3D@@@Z");
    void DispatchComputeShader(IDeviceObject& device, uint32 x, uint32 y, uint32 z) const
        FC4_VULKAN("?DispatchComputeShader@CShaderHandler@@QEBAXAEAVIDeviceObject@Device3D@@KKK@Z");

    // GatherParameterData<stage>: binds what a shader reads of one provider of parameters. Returns how many. The last
    // parameter is Direct3D's cache of what is bound.
    struct SSlot {
        uint32 m_offset;  // of the parameter in the provider
        uint32 m_slot;
    };
    struct SProviderInfo {
        ndVector<SSlot> m_samplers, m_textures, m_readWriteViews;
        uint32 m_constantBufferSlot;  // ~0: none
    };
    uint32 GatherVertex(IDeviceObject& device, const IShaderParameterProvider& provider, const SProviderInfo& info,
                        void* cache) const
        FC4_VULKAN(
            "??$GatherParameterData@U?$SShaderStatesTraits@UID3D11VertexShader@@$07$0O@$0BA@$0A@H@Device3"
            "D@@@CShaderHandler@@AEBAKAEAVIDeviceObject@Device3D@@AEBVIShaderParameterProvider@@AEBUSProv"
            "iderInfo@CShaderDataBase@@AEAV?$CShaderStatesCache@U?$SShaderStatesTraits@UID3D11VertexShade"
            "r@@$07$0O@$0BA@$0A@H@Device3D@@@2@@Z");
    uint32 GatherPixel(IDeviceObject& device, const IShaderParameterProvider& provider, const SProviderInfo& info,
                       void* cache) const
        FC4_VULKAN(
            "??$GatherParameterData@U?$SShaderStatesTraits@UID3D11PixelShader@@$0BA@$0O@$0BA@$07USPixelSh"
            "aderExtraData@Device3D@@@Device3D@@@CShaderHandler@@AEBAKAEAVIDeviceObject@Device3D@@AEBVISh"
            "aderParameterProvider@@AEBUSProviderInfo@CShaderDataBase@@AEAV?$CShaderStatesCache@U?$SShade"
            "rStatesTraits@UID3D11PixelShader@@$0BA@$0O@$0BA@$07USPixelShaderExtraData@Device3D@@@Device3"
            "D@@@2@@Z");
    uint32 GatherCompute(IDeviceObject& device, const IShaderParameterProvider& provider, const SProviderInfo& info,
                         void* cache) const
        FC4_VULKAN(
            "??$GatherParameterData@U?$SShaderStatesTraits@UID3D11ComputeShader@@$07$0O@$0BA@$07H@Device3"
            "D@@@CShaderHandler@@AEBAKAEAVIDeviceObject@Device3D@@AEBVIShaderParameterProvider@@AEBUSProv"
            "iderInfo@CShaderDataBase@@AEAV?$CShaderStatesCache@U?$SShaderStatesTraits@UID3D11ComputeShad"
            "er@@$07$0O@$0BA@$07H@Device3D@@@2@@Z");

    bool m_isComputeOnly;  // Begin binds no shaders
    const CShaderDataVulkan* m_vertexShader;
    const CShaderDataVulkan* m_pixelShader;
    const CShaderDataVulkan* m_computeShader;
    const CShaderDataVulkan* m_hullShader;
    ndVector<const CSamplerState*> m_hullSamplers;
    const CShaderDataVulkan* m_domainShader;
    ndVector<const CSamplerState*> m_domainSamplers;
    const CShaderDataVulkan* m_geometryShader;
    ndVector<const CSamplerState*> m_geometrySamplers;
    ndVector<const CSamplerState*> m_vertexSamplers, m_pixelSamplers, m_computeSamplers;  // by slot
    uint64 unk_98;
    void* m_family;
    uint32 m_renderStates;
};
FC4_SIZE(CShaderHandlerVulkan::SProviderInfo, 0x38);
FC4_OFFSET(CShaderHandlerVulkan, m_vertexSamplers, 0x68);
FC4_OFFSET(CShaderHandlerVulkan, m_computeSamplers, 0x88);
FC4_OFFSET(CShaderHandlerVulkan, m_renderStates, 0xa8);

class CSamplerState {  // partial
public:
    const CSamplerStateLevelVulkan* m_levels[6];  // by quality
    uint32 m_level;                               // the one in use
};
FC4_OFFSET(CSamplerState, m_level, 0x30);

static void SetSamplers(GfxVkStage stage, const ndVector<const CSamplerState*>& samplers) {
    for (uint32 i = 0; i < samplers.Size() && i < GFXVK_SAMPLER_SLOTS; ++i) {
        const CSamplerState* state = samplers.Begin()[i];
        const CSamplerStateLevelVulkan* level = state ? state->m_levels[state->m_level] : nullptr;
        if (level)
            g_vulkan->SetSampler(stage, i, level->m_sampler);
    }
}

static void ForgetProviders(IDeviceObject& device) {  // SetParameters skips providers that it finds here
    memset(reinterpret_cast<unsigned char*>(&device) + sizeof(IDeviceObject), 0, 0x100);
}

// 1801814B0
unsigned int CShaderHandlerVulkan::Begin(IDeviceObject& device, bool, CRenderStatesStack& states,
                                         const CRenderStateManager& manager) const {
    ForgetProviders(device);
    PushRenderStates(&states, m_renderStates, &manager);
    if (m_isComputeOnly)
        return 1;
    g_vulkan->SetShader(GFXVK_VS, VulkanObject<GfxShaderObject>(m_vertexShader->m_shader));
    g_vulkan->SetShader(GFXVK_PS, VulkanObject<GfxShaderObject>(m_pixelShader->m_shader));
    SetSamplers(GFXVK_VS, m_vertexSamplers);
    SetSamplers(GFXVK_PS, m_pixelSamplers);
    if (m_hullShader || m_domainShader || m_geometryShader)
        VULKAN_NOT_YET("hull, domain and geometry shaders, of which the game's data has none");
    return 1;
}

// 18017E5E0
void CShaderHandlerVulkan::BeginComputeShader(IDeviceObject& device) const {
    ForgetProviders(device);
    static_cast<CRenderDeviceD3D11*>(device.m_device)->_BeginComputeShader();
    g_vulkan->SetShader(GFXVK_CS, VulkanObject<GfxShaderObject>(m_computeShader->m_shader));
}

// 180181810
void CShaderHandlerVulkan::DispatchComputeShader(IDeviceObject& device, uint32 x, uint32 y, uint32 z) const {
    if (!m_computeShader)
        return;
    SetSamplers(GFXVK_CS, m_computeSamplers);
    GetThreadGroupSize(m_computeShader, x, y, z, x, y, z);
    device.m_device->_Dispatch(x, y, z);
}

struct ShaderParameterMethods {  // IShaderParameter's table
    void* m_destructor;
    void** (*GetTextureView)(const void* parameter, void* result);  // the view is the first thing in the result
    void* (*GetSamplerState)(const void* parameter);
    void** (*GetReadWriteView)(const void* parameter, void* result);
};

static uint32 Gather(GfxVkStage stage, IDeviceObject& device, const IShaderParameterProvider& provider,
                     const CShaderHandlerVulkan::SProviderInfo& info) {
    const unsigned char* base = reinterpret_cast<const unsigned char*>(&provider);
    const auto methods = [&](uint32 offset) {
        return *reinterpret_cast<ShaderParameterMethods* const*>(base + offset);
    };
    uint32 count = 0;
    if (info.m_constantBufferSlot != ~0u) {
        if (base[9])  // changed since
            UpdateConstantBuffer(&provider, &device);
        void* const* buffer = *reinterpret_cast<void* const* const*>(base + 0x10);  // CConstantBuffer
        if (info.m_constantBufferSlot < GFXVK_CONSTANT_SLOTS)
            g_vulkan->SetConstantBuffer(stage, info.m_constantBufferSlot, VulkanObject<GfxBufferObject>(buffer[2]));
    }
    for (const auto* i = info.m_samplers.Begin(); i != info.m_samplers.End(); ++i, ++count)
        if (i->m_slot < GFXVK_SAMPLER_SLOTS)
            g_vulkan->SetSampler(
                stage, i->m_slot,
                VulkanObject<GfxSamplerObject>(methods(i->m_offset)->GetSamplerState(base + i->m_offset)));
    void* result[2];
    // Slots 16 to 19 are used by some pixel shaders: the original's cache of 16 lets them run into its constant buffers
    for (const auto* i = info.m_textures.Begin(); i != info.m_textures.End(); ++i, ++count)
        if (i->m_slot < GFXVK_RESOURCE_SLOTS)
            g_vulkan->SetView(
                stage, i->m_slot,
                VulkanObject<GfxViewObject>(*methods(i->m_offset)->GetTextureView(base + i->m_offset, result)));
    for (const auto* i = info.m_readWriteViews.Begin(); i != info.m_readWriteViews.End(); ++i, ++count) {
        GfxViewObject* view =
            VulkanObject<GfxViewObject>(*methods(i->m_offset)->GetReadWriteView(base + i->m_offset, result));
        if (i->m_slot < GFXVK_UNORDERED_SLOTS && g_vulkan->readWriteViews[stage][i->m_slot] != view)
            g_vulkan->SetReadWriteView(stage, i->m_slot, view, stage == GFXVK_CS ? ~0u : 0);  // hidden counters
    }
    return count;
}

// 1801839E0
uint32 CShaderHandlerVulkan::GatherVertex(IDeviceObject& device, const IShaderParameterProvider& provider,
                                          const SProviderInfo& info, void*) const {
    return Gather(GFXVK_VS, device, provider, info);
}

// 180184260
uint32 CShaderHandlerVulkan::GatherPixel(IDeviceObject& device, const IShaderParameterProvider& provider,
                                         const SProviderInfo& info, void*) const {
    return Gather(GFXVK_PS, device, provider, info);
}

// 1801844F0
uint32 CShaderHandlerVulkan::GatherCompute(IDeviceObject& device, const IShaderParameterProvider& provider,
                                           const SProviderInfo& info, void*) const {
    return Gather(GFXVK_CS, device, provider, info);
}
