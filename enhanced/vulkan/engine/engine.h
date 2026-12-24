// The engine's device layer (Device3D) over Vulkan: replacements of the original's functions, in force only with the
// setting renderer=1. The engine's structures keep their shape and their fields; what they point at are the objects of
// vk_objects.h instead of Direct3D's. docs/vulkan.md lists what is replaced and what isn't yet.
//
// A replacement is a member of a class derived from the original's, without data of its own, under the original's
// decorated name (tools/build_enhanced.py).
#pragma once
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"
#include "runtime/enhanced.h"
#include "vulkan/vk_context.h"
#include "vulkan/vk_format.h"
#include "vulkan/vk_platform.h"

// The game's own of a function that is replaced only for Vulkan: FC4_ORIGINAL(..., "vulkan$?Foo@CBar@@QEAAXXZ", ...).
#define FC4_VULKAN(decorated) __asm__("vulkan$" decorated)

namespace Device3D {
class CRenderDeviceVulkan : public CRenderDeviceD3D11 {
public:
    // In place of CreateAndInitialize (18018ADB0).
    static void Create(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                       MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality)
        FC4_VULKAN("?CreateAndInitialize@Device3D@@YAXKKAEBVCPlatformContext@@KW4Enum@MultiSampleType@1@I@Z");

    // The slots of CRenderDevice's table that Direct3D stood behind. The others are the original's: they only read and
    // write the device's own fields.
    CTexture* CreateTexture(const void* data, uint32 size, const void* header, ColorSpace::Enum colorSpace,
                            uint32 skipMips) override;
    ID3D11Device* GetD3D11Device() override;
    ID3D11DeviceContext* _GetD3D11DeviceContext() override;
    ID3D11DeviceContext* GetD3D11ImmediateDeviceContext() override;
    void _SetDepthClipPlanes(float minZ, float maxZ) override;
    void _BeginFrame() override;
    void _UnbindShaderResources() override;
    void Flip(const SFlipParams& params) override;
    void OnResizeSwapChainSurfaces() override;
    CSmartPtr<CSurface> GetSwapChainSurface(unsigned int handle) override;
    EReadyLevel GetReadyLevel() override;
    bool ResetDevice() override;
    void ReInitialize(uint32 width, uint32 height, uint32 refreshRate, const CPlatformContext& context,
                      MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) override;
    void Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                    MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) override;
    void Release() override;
    void _SetScissorRect(int left, int top, int right, int bottom) override;
    void _ResetStreamSource(uint32 stream) override;
    using CRenderDevice::_SetDepthStencil;
    using CRenderDevice::_SetRenderTarget;
    void _SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) override;
    void _SetDepthStencil(CSmartPtr<CSurface> surface) override;
    void _ResolveColor(CSmartPtr<CSurface> surface, uint32 renderTarget, bool clear) override;
    void _ResolveColor(CTexture* texture, uint32 renderTarget, bool clear) override;
    void CopyResource(CTexture* dest, CTexture* source) override;
    void CopySubResource(CTexture* dest, unsigned int destMip, unsigned int destSlice, unsigned int destX,
                         unsigned int destY, unsigned int destZ, CTexture* source, unsigned int sourceMip,
                         unsigned int sourceSlice) override;
    void CopySubResource(CStructuredBufferTypeless* dest, unsigned int destOffset,
                         CStructuredBufferTypeless* source) override;
    void Copy(CStructuredBufferTypeless* dest, CStructuredBufferTypeless* source) override;
    void UpdateSubResource(CStructuredBufferTypeless* dest, unsigned int offset, const void* data,
                           unsigned int size) override;
    void _ApplyRenderStates(uint64 id, const CRenderStates& states, uint32 unused) override;
    void _ApplyRenderStatesDynamicOnly(uint64 id, const CRenderStates& states,
                                       const CRenderStatesDynamicValues& values) override;
    void _DrawPrimitive(const PrimitiveType::Enum type, uint32 startVertex, uint32 primitiveCount) override;
    void _DrawIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32 minVertex, uint32 vertexCount,
                               uint32 startIndex, uint32 primitiveCount) override;
    void _DrawInstancedIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32 minVertex,
                                        uint32 vertexCount, uint32 startIndex, uint32 primitiveCount,
                                        uint32 instanceCount) override;
    void _DrawInstancedPrimitive(const PrimitiveType::Enum type, uint32 primitiveCount, uint32 instanceCount,
                                 uint32 startVertex) override;
    void _Dispatch(uint32 x, uint32 y, uint32 z) override;
    bool IsVirtualTextureSupported() override;
    bool IsInFullscreen() override;
    SStateCache* GetStateCache() override;
    void _BeginComputeShader() override;
    void _EndComputeShader() override;

private:
    CRenderDeviceVulkan() {}
    void SetSize(uint32 width, uint32 height, const CPlatformContext& context);
    void ApplyViewport();
    void Resolve(CTexture* source, CTexture* dest);
    bool PrepareDraw(PrimitiveType::Enum type);
    void GetWindowSize(const CSwapChain& swapChain, uint32& width, uint32& height) const;
    bool MakeBackBuffer(CSwapChain& swapChain);
};
FC4_SIZE(CRenderDeviceVulkan, sizeof(CRenderDeviceD3D11));
}  // namespace Device3D

// What the engine's immediate context is here: always recording.
extern VulkanContext* g_vulkan;

// Notes something the renderer doesn't do yet, once for each place in the code that says so.
#define VULKAN_NOT_YET(text)              \
    do {                                  \
        static bool said;                 \
        if (!said) {                      \
            said = true;                  \
            EnhancedLog("Vulkan: " text); \
        }                                 \
    } while (0)
void VulkanAttachPresentation();         // window.cpp: after the device, before the window
void VulkanLogError(const char* doing);  // with GfxVk_SetError's text

// nativeSurfaceFormat, 1825ED3E0 (the MAP has two of that name, so it can't be the original's by name)
extern const DXGI_FORMAT s_surfaceFormats[Device3D::SurfaceFormat::Count];
Device3D::SurfaceFormat::Enum VulkanSurfaceFormat(DXGI_FORMAT format);  // the first that is made as this one

// `from` null: the whole level. Between images, staging textures, and from one to the other.
struct VulkanBox {
    uint32 left, top, front, right, bottom, back;
};
void VulkanCopyTexture(GfxTextureObject* to, uint32 toLevel, uint32 toSlice, uint32 x, uint32 y, uint32 z,
                       GfxTextureObject* from, uint32 fromLevel, uint32 fromSlice, const VulkanBox* box);
void VulkanWriteTexture(GfxTextureObject* to, uint32 level, uint32 slice, const VulkanBox* box, const void* data,
                        uint32 rowPitch, uint32 slicePitch);
void VulkanWriteBuffer(GfxBufferObject* to, uint32 offset, const void* data, uint32 size);
void VulkanCopyBuffer(GfxBufferObject* to, uint32 toOffset, GfxBufferObject* from, uint32 fromOffset, uint32 size);
void VulkanWait(u64 point);  // until the GPU is past it, sending what has been recorded if it must

template <class T>
__forceinline T* VulkanObject(void* pointer) {  // the object in one of the engine's fields
    return GfxObject_As<T>(pointer);
}
template <class T>
__forceinline T* EngineObject(GfxObject* object) {  // the other way
    return reinterpret_cast<T*>(object);
}
