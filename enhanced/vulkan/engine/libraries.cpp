// What stands outside the device layer and speaks Direct3D: NVIDIA's effect libraries, which take only Direct3D
// objects, so their effects are off with Vulkan; and the question which multisampling the device can do.
#include "vulkan/engine/engine.h"

class CRenderCapsMultiSamplingType {
public:
    uint32 m_type;  // Device3D::MultiSampleType::Enum
    uint32 m_qualityLevels;
};

// The formats are the back buffer's and HDR's.
void GetMultiSamplingTypes(DXGI_FORMAT format, ndVector<CRenderCapsMultiSamplingType>& types) FC4_VULKAN(
    "?GetMultiSamplingSupportedTypes@?A0xd3245509@@YAXW4DXGI_FORMAT@@AEAV?$ndVector@VCRenderCapsMultiSamplingType"
    "@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@Z");
// ndVector<8 bytes>::MoreItems, which the linker kept under another type's name (called at 1801855F0)
void* MoreItems(void* vector, void* end, uint64 count) __asm__(
    "?MoreItems@?$ndVector@UKillEntry@CFCXCountersComponent@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@IEAA"
    "PEAUKillEntry@CFCXCountersComponent@@PEAU23@_K@Z");

// 1801855F0
void GetMultiSamplingTypes(DXGI_FORMAT, ndVector<CRenderCapsMultiSamplingType>& types) {
    const VkSampleCountFlags counts =
        gfxVk.properties.limits.framebufferColorSampleCounts & gfxVk.properties.limits.framebufferDepthSampleCounts;
    for (uint32 type = Device3D::MultiSampleType::Samples2; type <= Device3D::MultiSampleType::Samples8; ++type) {
        if (counts & 1u << (type - 1))
            *static_cast<CRenderCapsMultiSamplingType*>(MoreItems(&types, types.End(), 1)) = {type, 1};
    }
}

// CHBAORenderer::CreateInstance, 1803062C0: none, as on a machine the library refuses
void* CreateHBAO() FC4_VULKAN("?CreateInstance@CHBAORenderer@@SAQEAV1@XZ");
void* CreateHBAO() {
    return nullptr;
}

// nvTXAA: Initialize (1802F88B0) does nothing unless the device says that it is NVIDIA's, which this one doesn't.

FC4_EXTERN uint32 s_godraysManagers __asm__("?ms_managerInstanceCount@CNvidiaGodraysManager@nvGodrays@@0IA");
FC4_EXTERN uint32 s_shadowManagers __asm__("?ms_managerInstanceCount@CNvidiaPCSSManager@nvPCSS@@0IA");

// 1802FD6F0
void InitializeGodrays(void* manager, void* textures)
    FC4_VULKAN("?Initialize@CNvidiaGodraysManager@nvGodrays@@QEAAXAEAVCVolatileTextureManager@@@Z");
void InitializeGodrays(void*, void*) {
    ++s_godraysManagers;
}

// 180317440
void ComputeGodrays(void* manager, const void* params)
    FC4_VULKAN("?ComputeGodrays@CNvidiaGodraysManager@nvGodrays@@QEAAXAEBUGodraysParams@2@@Z");
void ComputeGodrays(void*, const void*) {
    VULKAN_NOT_YET("NVIDIA's god rays");
}

// 1802FD790
void InitializeSoftShadows(void* manager) FC4_VULKAN("?Initialize@CNvidiaPCSSManager@nvPCSS@@QEAAXXZ");
void InitializeSoftShadows(void*) {
    ++s_shadowManagers;
}

// 1803066D0
void ComputeShadowMask(void* manager, const void* params)
    FC4_VULKAN("?ComputeShadowMask@CNvidiaPCSSManager@nvPCSS@@QEAAXAEBUSPCSSParams@2@@Z");
void ComputeShadowMask(void*, const void*) {
    VULKAN_NOT_YET("NVIDIA's soft shadows");
}

// 1802F8030  Without the library, which is at +8, RenderIntoGBuffer draws nothing.
void InitializeFur(void** manager) FC4_VULKAN("?Init@CNvidiaFurManager@@QEAAXXZ");
void InitializeFur(void** manager) {
    manager[1] = nullptr;
}
