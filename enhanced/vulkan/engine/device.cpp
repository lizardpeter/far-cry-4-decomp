// CRenderDeviceVulkan: what the renderer asks of a graphics API, over Vulkan.
//
// A frame is always being recorded, from Initialize on: Flip ends one and begins the next. So the device's calls can be
// made at any time, as on Direct3D's immediate context, and as there by one thread at a time.
#include "code/core/thread/critsection.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/rendercaps.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderstatecachenative.h"
#include "vulkan/engine/engine.h"
#include "code/graphicstoolbox/device3d/structuredbuffer.h"

class CConstantBufferPool {
public:
    void ResetPool();
};
class CSystemDetectionHelper {
public:
    static void UpdateDxFutureLevel(uint32 major, uint32 minor);
};
FC4_CRT void exit(int code);
extern "C" __declspec(dllimport) int IsIconic(HWND window);
FC4_EXTERN uint32 D3D11FrameCounter;  // frames presented

VulkanContext* g_vulkan;

void VulkanLogError(const char* doing) {
    char line[400], *out = line;
    const char* const parts[] = {"Vulkan: ", doing, ": ", gfxVk.error};
    for (const char* part : parts)
        while (*part && out < line + sizeof(line) - 1)
            *out++ = *part++;
    *out = 0;
    EnhancedLog(line);
}

namespace Device3D {
FC4_EXTERN CCritSection lockSetRenderTarget;
FC4_EXTERN CCritSection lockSetDepthStencil;
const uint32 wmToggledFullscreen = 0x793;

// The states in force, and what stands in for none: Direct3D's defaults.
static struct {
    GfxBlendObject *blend, *defaultBlend;
    GfxDepthStencilObject *depthStencil, *defaultDepthStencil;
    GfxRasterizerObject *rasterizer, *defaultRasterizer;
    uint32 stencilRef;
    bool changed;
} s_states;

static void SetDefaultStates() {
    s_states.blend = s_states.defaultBlend;
    s_states.depthStencil = s_states.defaultDepthStencil;
    s_states.rasterizer = s_states.defaultRasterizer;
    s_states.stencilRef = 0;
    s_states.changed = true;
}

static void MakeDefaultStates() {
    GfxVkBlendState blend = {};
    for (VkPipelineColorBlendAttachmentState& target : blend.targets)
        target.colorWriteMask = 0xf;
    GfxVkDepthStencilState depthStencil = {};
    depthStencil.depthTest = depthStencil.depthWrite = true;
    depthStencil.depthCompare = VK_COMPARE_OP_LESS;
    GfxVkRasterizerState rasterizer = {};
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.depthClip = true;
    s_states.defaultBlend = GfxBlendObject_Get(&blend);
    s_states.defaultDepthStencil = GfxDepthStencilObject_Get(&depthStencil);
    s_states.defaultRasterizer = GfxRasterizerObject_Get(&rasterizer);
    SetDefaultStates();
}

// ---- start and end ----
void CRenderDeviceVulkan::Create(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                                 MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    ms_instance = new CRenderDeviceVulkan;
    ms_instance->Initialize(width, height, context, refreshRate, multiSampleType, multiSampleQuality);
}

void CRenderDeviceVulkan::SetSize(uint32 width, uint32 height, const CPlatformContext& context) {
    m_useWindowSize = !context.m_fullscreen && context.m_useDesktopResolution;
    m_videoMode.fAspectRatio =
        context.m_fullscreen ? context.m_aspectRatio : static_cast<float>(width) / static_cast<float>(height);
    m_videoMode.iWidth = width;
    m_videoMode.iHeight = height;
}

void CRenderDeviceVulkan::Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32,
                                     MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    m_canChangeWindowStyle = context.m_canChangeWindowStyle && !context.m_isEditor;
    GfxVkInitParms parms = {};
    parms.presents = true;
    if (!GfxVk_Init(&parms)) {
        VulkanLogError("the device; set renderer=0 for Direct3D 11");
        exit(-1);
    }
    EnhancedLog(gfxVk.properties.deviceName);
    for (uint32 i = 0; i < gfxVk.memory.memoryHeapCount; ++i)
        if (gfxVk.memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
            m_dedicatedVideoMemory += gfxVk.memory.memoryHeaps[i].size;
    // m_isATI and m_isNVIDIA stay false: they stand for the makers' Direct3D libraries
    m_gpuCount = 1;
    m_shaderModelMajor = 11;
    m_shaderModelMinor = 0;
    CSystemDetectionHelper::UpdateDxFutureLevel(m_shaderModelMajor, m_shaderModelMinor);
    m_driverConcurrentCreates = true;

    g_vulkan = VulkanContext_Create();
    g_vulkan->BeginFrame();
    MakeDefaultStates();

    CRenderCaps::SetInstance(new CRenderCaps);
    if (context.m_detectResolutions)
        CRenderCaps::GetInstance()->FetchCaps(context);
    SetSize(width, height, context);
    DetectMultiMonitorAndWidescreen(context);
    m_multiSampleType = multiSampleType;
    m_multiSampleQuality = multiSampleQuality;
    m_sampleCount = 1;
    m_maxFrameInQueueForGPU = EDynamicBuffer_Single;
    m_mainWindow = context.m_hWnd;
    m_viewWindow = context.m_viewWindow;
    if (context.m_viewWindow || context.m_useDesktopResolution) {
        if (context.m_fullscreen)
            ShowWindow(context.m_hWnd, SW_SHOW);
    }
    if (!context.m_useDesktopResolution)
        GetSwapChain(context.m_viewWindow);
    m_isInFullscreen = context.m_fullscreen;
    m_initialized = true;
    m_scissorEnabled = false;
    m_readyLevel = EReadyLevel_Ready;
}

void CRenderDeviceVulkan::ReInitialize(uint32 width, uint32 height, uint32, const CPlatformContext& context,
                                       MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    m_canChangeWindowStyle = context.m_canChangeWindowStyle && !context.m_isEditor;
    _UnbindShaderResources();
    SetSize(width, height, context);
    m_multiSampleType = multiSampleType;
    m_multiSampleQuality = multiSampleQuality;
    DetectMultiMonitorAndWidescreen(context);
}

void CRenderDeviceVulkan::Release() {
    for (auto& target : m_renderTargets)
        target = CSmartPtr<CSurface>();
    m_depthStencil = CSmartPtr<CSurface>();
    for (CSwapChain* swapChain = m_swapChains.Begin(); swapChain != m_swapChains.End(); ++swapChain) {
        swapChain->m_surface = CSmartPtr<CSurface>();
        swapChain->m_texture = nullptr;
    }
    g_vulkan->EndFrame();
    GfxVk_DetachWindow();
    GfxObject_Release(g_vulkan);
    g_vulkan = nullptr;
    vk.DeviceWaitIdle(gfxVk.device);
    GfxObjects_Shutdown();
    GfxVkPipelines_Shutdown();
    GfxVk_Shutdown();
    if (CRenderCaps::GetInstance())
        CRenderCaps::GetInstance()->__vecDelDtor(1);
    CRenderCaps::SetInstance(nullptr);
    m_initialized = false;
}

ID3D11Device* CRenderDeviceVulkan::GetD3D11Device() {
    VULKAN_NOT_YET("something still asks for the Direct3D device");
    return nullptr;
}
ID3D11DeviceContext* CRenderDeviceVulkan::_GetD3D11DeviceContext() {
    VULKAN_NOT_YET("something still asks for the Direct3D context");
    return nullptr;
}
ID3D11DeviceContext* CRenderDeviceVulkan::GetD3D11ImmediateDeviceContext() {
    return _GetD3D11DeviceContext();
}

SStateCache* CRenderDeviceVulkan::GetStateCache() {
    VULKAN_NOT_YET("something still uses the cache of Direct3D's state");
    return m_stateCache;
}

bool CRenderDeviceVulkan::IsVirtualTextureSupported() {
    return m_dedicatedVideoMemory >= 0x80000000;
}

// ---- targets and passes ----
void CRenderDeviceVulkan::_SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) {
    if (m_renderTargets[index] == surface)
        return;
    m_dirtyViewport = true;
    lockSetRenderTarget.Lock();
    m_renderTargets[index] = surface;
    lockSetRenderTarget.Unlock();
    const GfxTextureObject* texture =
        surface ? VulkanObject<GfxTextureObject>(surface->m_texture->m_nativeResource) : nullptr;
    if (texture)
        m_sampleCount = texture->image.samples;
}

void CRenderDeviceVulkan::_SetDepthStencil(CSmartPtr<CSurface> surface) {
    if (m_depthStencil == surface)
        return;
    if (m_depthStencil)
        m_dirtyViewport = true;
    lockSetDepthStencil.Lock();
    m_depthStencil = surface;
    lockSetDepthStencil.Unlock();
    const GfxTextureObject* texture =
        surface ? VulkanObject<GfxTextureObject>(surface->m_texture->m_nativeResource) : nullptr;
    if (texture)
        m_sampleCount = texture->image.samples;
}

void CRenderDeviceVulkan::ApplyViewport() {
    g_vulkan->device.SetViewport(m_viewport.TopLeftX + m_viewportOffset[0], m_viewport.TopLeftY + m_viewportOffset[1],
                                 m_viewport.Width + m_viewportOffset[2], m_viewport.Height + m_viewportOffset[3],
                                 m_viewport.MinDepth, m_viewport.MaxDepth);
}

// What the original changes during a pass comes into force with the next; so here.
void CRenderDeviceVulkan::_SetDepthClipPlanes(float minZ, float maxZ) {
    m_viewport.MinDepth = minZ;
    m_viewport.MaxDepth = maxZ;
}

void CRenderDeviceVulkan::_UnbindShaderResources() {
    g_vulkan->ReleaseBindings();
    SetDefaultStates();
}

void CRenderDeviceVulkan::_BeginFrame() {
    _UnbindShaderResources();
    m_hasBegunFrame = true;
    GfxTargetObject *colors[5], *depth = nullptr;
    uint32 count = 0;
    for (uint32 i = 0; i < 5; ++i) {
        colors[i] =
            m_renderTargets[i] ? VulkanObject<GfxTargetObject>(m_renderTargets[i]->GetRenderTargetView()) : nullptr;
        if (colors[i])
            count = i + 1;
    }
    if (m_depthStencil) {
        CTexture* texture = m_depthStencil->m_texture;
        depth = VulkanObject<GfxTargetObject>(m_depthStencil->m_isReadOnly ? texture->GetDepthStencilReadOnlyView()
                                                                           : texture->GetDepthStencilView());
    }
    if (m_hasPendingClear) {
        m_hasPendingClear = false;
        if (m_clearFlags & ClearMode::ColorBuffer)
            for (uint32 i = 0; i < count; ++i)
                if (colors[i])
                    g_vulkan->device.ClearColor(&colors[i]->target, &m_clearColor.x);
        if (depth && !depth->target.readOnly && (m_clearFlags & (ClearMode::ZBuffer | ClearMode::StencilBuffer)))
            g_vulkan->device.ClearDepthStencil(&depth->target, m_clearFlags & ClearMode::ZBuffer, m_clearDepth,
                                               m_clearFlags & ClearMode::StencilBuffer, m_clearStencil);
    }
    g_vulkan->SetTargets(count, colors, depth);
    ApplyViewport();
}

void CRenderDeviceVulkan::_BeginComputeShader() {
    uint32 x, y, width, height;
    _GetViewport(x, y, width, height);
    for (uint32 i = 0; i < 5; ++i)
        _SetRenderTarget(i, CSmartPtr<CSurface>());
    _SetDepthStencil(CSmartPtr<CSurface>());
    _SetViewport(x, y, width, height);
    _BeginFrame();
}

void CRenderDeviceVulkan::_EndComputeShader() {
    for (uint32 slot = 0; slot < GFXVK_RESOURCE_SLOTS; ++slot)
        g_vulkan->SetView(GFXVK_CS, slot, nullptr);
    for (uint32 slot = 0; slot < GFXVK_UNORDERED_SLOTS; ++slot)
        g_vulkan->SetReadWriteView(GFXVK_CS, slot, nullptr, ~0u);
    _EndFrame();
}

void CRenderDeviceVulkan::_SetScissorRect(int left, int top, int right, int bottom) {
    m_scissorRect.left = left;
    m_scissorRect.top = top;
    m_scissorRect.right = right;
    m_scissorRect.bottom = bottom;
    const int rect[4] = {left, top, right - left, bottom - top};
    g_vulkan->device.SetScissor(rect);
}

// ---- states and draws ----
void CRenderDeviceVulkan::_ApplyRenderStates(uint64 id, const CRenderStates& states, uint32) {
    const CRenderStatesNativeObjects& native = m_renderStateCache->GetRenderStatesNative(id, states);
    if (native.m_blendState)
        s_states.blend = VulkanObject<GfxBlendObject>(native.m_blendState);
    if (native.m_depthStencilState)
        s_states.depthStencil = VulkanObject<GfxDepthStencilObject>(native.m_depthStencilState);
    if (native.m_rasterizerState)
        s_states.rasterizer = VulkanObject<GfxRasterizerObject>(native.m_rasterizerState);
    s_states.changed = true;
}

void CRenderDeviceVulkan::_ApplyRenderStatesDynamicOnly(uint64, const CRenderStates&,
                                                        const CRenderStatesDynamicValues& values) {
    const float scale = 1.0f / 255.0f;
    const uint32 factor = values.m_blendFactor;
    const float blendFactor[4] = {(factor >> 16 & 0xff) * scale, (factor >> 8 & 0xff) * scale, (factor & 0xff) * scale,
                                  (factor >> 24) * scale};
    g_vulkan->device.SetBlendFactor(blendFactor);
    s_states.stencilRef = values.m_stencilRef;
    s_states.changed = true;
}

void CRenderDeviceVulkan::_ResetStreamSource(uint32 stream) {
    g_vulkan->SetVertexBuffer(stream, nullptr, 0, 0);
    g_vulkan->SetView(GFXVK_VS, stream, nullptr);
}

static uint32 VertexCount(PrimitiveType::Enum type, uint32 primitives) {
    switch (type) {
    case PrimitiveType::TriangleList:
        return primitives * 3;
    case PrimitiveType::TriangleStrip:
        return primitives + 2;
    case PrimitiveType::LineList:
        return primitives * 2;
    case PrimitiveType::LineStrip:
        return primitives + 1;
    case PrimitiveType::LineListAdjacency:
        return primitives * 4;
    default:
        return 0;  // the original draws nothing either, but for patches
    }
}

bool CRenderDeviceVulkan::PrepareDraw(PrimitiveType::Enum type) {
    VkPrimitiveTopology topology;
    switch (type) {
    case PrimitiveType::TriangleList:
        topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        break;
    case PrimitiveType::TriangleStrip:
        topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        break;
    case PrimitiveType::LineList:
        topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        break;
    case PrimitiveType::LineStrip:
        topology = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
        break;
    case PrimitiveType::TrianglePatchList:
    case PrimitiveType::QuadPatchList:
        VULKAN_NOT_YET("tessellated draws");
        return false;
    case PrimitiveType::LineListAdjacency:
        VULKAN_NOT_YET("lines with neighbours");
        return false;
    default:
        return false;
    }
    g_vulkan->device.SetTopology(topology);
    if (s_states.changed) {
        s_states.changed = false;
        g_vulkan->SetStates(s_states.blend, s_states.depthStencil, s_states.rasterizer,
                            static_cast<unsigned char>(s_states.stencilRef));
    }
    return true;
}

static void Drawn(bool ok) {
    static uint32 failures;
    if (!ok && failures++ < 20)  // the same draw comes back every frame
        VulkanLogError("a draw");
}

void CRenderDeviceVulkan::_DrawPrimitive(const PrimitiveType::Enum type, uint32 startVertex, uint32 primitiveCount) {
    if (PrepareDraw(type))
        Drawn(g_vulkan->Draw(VertexCount(type, primitiveCount), 1, startVertex, 0));
}

void CRenderDeviceVulkan::_DrawIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32, uint32,
                                                uint32 startIndex, uint32 primitiveCount) {
    if (PrepareDraw(type))
        Drawn(g_vulkan->DrawIndexed(VertexCount(type, primitiveCount), 1, startIndex, baseVertex, 0));
}

void CRenderDeviceVulkan::_DrawInstancedIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32,
                                                         uint32, uint32 startIndex, uint32 primitiveCount,
                                                         uint32 instanceCount) {
    if (PrepareDraw(type))
        Drawn(g_vulkan->DrawIndexed(VertexCount(type, primitiveCount), instanceCount, startIndex, baseVertex, 0));
}

void CRenderDeviceVulkan::_DrawInstancedPrimitive(const PrimitiveType::Enum type, uint32 primitiveCount,
                                                  uint32 instanceCount, uint32 startVertex) {
    if (PrepareDraw(type))
        Drawn(g_vulkan->Draw(VertexCount(type, primitiveCount), instanceCount, startVertex, 0));
}

void CRenderDeviceVulkan::_Dispatch(uint32 x, uint32 y, uint32 z) {
    if (!g_vulkan->Dispatch(x, y, z))
        VulkanLogError("a dispatch");
}

// ---- copies ----
static GfxTextureObject* Object(CTexture* texture) {
    return texture ? VulkanObject<GfxTextureObject>(texture->m_nativeResource) : nullptr;
}

void CRenderDeviceVulkan::CopyResource(CTexture* dest, CTexture* source) {
    GfxTextureObject *to = Object(dest), *from = Object(source);
    if (!to || !from)
        return;
    for (uint32 slice = 0; slice < from->image.arrayLayers; ++slice)
        for (uint32 level = 0; level < from->image.mipLevels; ++level)
            VulkanCopyTexture(to, level, slice, 0, 0, 0, from, level, slice, nullptr);
}

void CRenderDeviceVulkan::CopySubResource(CTexture* dest, unsigned int destMip, unsigned int destSlice,
                                          unsigned int destX, unsigned int destY, unsigned int destZ, CTexture* source,
                                          unsigned int sourceMip, unsigned int sourceSlice) {
    const VulkanBox slice = {0, 0, sourceSlice, ~0u, ~0u, sourceSlice + 1};
    const bool isVolume = source->m_isVolume;  // whose "slice" is a depth
    VulkanCopyTexture(Object(dest), destMip, destSlice, destX, destY, destZ, Object(source), sourceMip,
                      isVolume ? 0 : sourceSlice, isVolume ? &slice : nullptr);
}

void CRenderDeviceVulkan::CopySubResource(CStructuredBufferTypeless* dest, unsigned int destOffset,
                                          CStructuredBufferTypeless* source) {
    if (source && dest)
        VulkanCopyBuffer(VulkanObject<GfxBufferObject>(dest->m_buffer), destOffset,
                         VulkanObject<GfxBufferObject>(source->m_buffer), 0, ~0u);
}

void CRenderDeviceVulkan::Copy(CStructuredBufferTypeless* dest, CStructuredBufferTypeless* source) {
    CopySubResource(dest, 0, source);
}

void CRenderDeviceVulkan::UpdateSubResource(CStructuredBufferTypeless* dest, unsigned int offset, const void* data,
                                            unsigned int size) {
    if (data && dest)
        VulkanWriteBuffer(VulkanObject<GfxBufferObject>(dest->m_buffer), offset, data, size);
}

// The whole of a multisampled target; of others the part inside the viewport, to the same place.
void CRenderDeviceVulkan::Resolve(CTexture* source, CTexture* dest) {
    GfxTextureObject *from = Object(source), *to = Object(dest);
    if (!from || !to)
        return;
    if (source->m_isMultiSampled) {
        g_vulkan->device.ResolveImage(&to->image, 0, 0, 0, 0, &from->image, 0, 0, to->image.format);
        return;
    }
    const VulkanBox box = {static_cast<uint32>(m_viewport.TopLeftX),
                           static_cast<uint32>(m_viewport.TopLeftY),
                           0,
                           static_cast<uint32>(m_viewport.TopLeftX) + static_cast<uint32>(m_viewport.Width),
                           static_cast<uint32>(m_viewport.TopLeftY) + static_cast<uint32>(m_viewport.Height),
                           1};
    VulkanCopyTexture(to, 0, 0, box.left, box.top, 0, from, 0, 0, &box);
}

void CRenderDeviceVulkan::_ResolveColor(CSmartPtr<CSurface> surface, uint32 renderTarget, bool) {
    if (m_renderTargets[renderTarget])
        Resolve(m_renderTargets[renderTarget]->m_texture, surface->m_texture);
}

void CRenderDeviceVulkan::_ResolveColor(CTexture* texture, uint32 renderTarget, bool) {
    if (m_renderTargets[renderTarget])
        Resolve(m_renderTargets[renderTarget]->m_texture, texture);
}

// The original first looks for a used texture of the same shape, as Direct3D takes long to make one. Vulkan's are cut
// from memory the renderer already has.
CTexture* CRenderDeviceVulkan::CreateTexture(const void* data, uint32 size, const void* header,
                                             ColorSpace::Enum colorSpace, uint32 skipMips) {
    CTexture* texture = new CTexture;
    texture->Initialize(data, size, header, colorSpace, skipMips);
    if (!texture->m_nativeResource) {
        delete texture;
        return nullptr;
    }
    return texture;
}

// ---- windows ----
// The renderer draws to an image of its own, which Flip copies to the window; m_swapChain stays null.
void CRenderDeviceVulkan::GetWindowSize(const CSwapChain& swapChain, uint32& width, uint32& height) const {
    width = m_videoMode.iWidth;
    height = m_videoMode.iHeight;
    RECT rect;
    if (m_useWindowSize && GetClientRect(static_cast<HWND>(swapChain.m_window), &rect) && rect.right > rect.left &&
        rect.bottom > rect.top) {
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }
}

bool CRenderDeviceVulkan::MakeBackBuffer(CSwapChain& swapChain) {
    uint32 width, height;
    GetWindowSize(swapChain, width, height);
    CTexture* texture = new CTexture;
    texture->Initialize(width, height, 1, SurfaceFormat::B8G8R8A8_UNORM, true, false, MultiSampleType::None, 0, true, 0,
                        1, false);
    if (texture->m_nativeResource) {
        swapChain.m_texture = texture;
        swapChain.m_surface = CreateSurfaceFromTexture(texture, 0);
    }
    const bool made = texture->m_nativeResource != nullptr;
    texture->Release();
    return made;
}

CSmartPtr<CSurface> CRenderDeviceVulkan::GetSwapChainSurface(unsigned int handle) {
    CSwapChain& swapChain = m_swapChains[handle];
    if (!swapChain.m_texture) {
        if (!gfxVk.swap.surface) {
            if (!GfxVk_AttachWindow(swapChain.m_window))
                VulkanLogError("the window");
        } else {
            VULKAN_NOT_YET("a second window: nothing is shown in it");
        }
        if (!MakeBackBuffer(swapChain))
            return CSmartPtr<CSurface>();
    }
    return swapChain.m_surface;
}

// Full screen is a window over the whole monitor that has the monitor to itself. The rest is the original's.
void CRenderDeviceVulkan::UpdateWindow() {
    const bool fullscreen = !m_useWindowSize && CRenderConfig::GetInstance()->m_startFullscreen != 0;
    static bool isApplied;
    if (!isApplied || m_isInFullscreen != fullscreen || m_wasFullscreen != fullscreen) {
        isApplied = true;
        if (fullscreen) {
            const HMONITOR monitor = MonitorFromWindow(m_mainWindow, MONITOR_DEFAULTTONEAREST);
            MONITORINFO info;
            info.cbSize = sizeof(info);
            if (GetMonitorInfoA(monitor, &info)) {
                SetWindowLongA(m_mainWindow, GWL_STYLE, WS_POPUP | WS_VISIBLE);
                SetWindowLongA(m_mainWindow, GWL_EXSTYLE, WS_EX_APPWINDOW);
                SetWindowPos(m_mainWindow, nullptr, info.rcMonitor.left, info.rcMonitor.top,
                             info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top,
                             SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
            }
            GfxVk_SetFullscreen(monitor);
        } else {
            GfxVk_SetFullscreen(nullptr);
        }
        if (m_isInFullscreen != fullscreen && m_mainWindow)
            PostMessageA(m_mainWindow, wmToggledFullscreen, fullscreen, 0);
        m_isInFullscreen = fullscreen;
    }
    UpdateIsBorderless();  // sets m_wasFullscreen
}

void CRenderDeviceVulkan::Flip(const SFlipParams& params) {
    _SetRenderTarget(0, CSmartPtr<CSurface>());
    _SetDepthStencil(CSmartPtr<CSurface>());
    CSwapChain& swapChain = m_swapChains[params.m_swapChainHandle];
    SetDeviceAccess(RTBlock::Render, RTBlock::Flip);
    _UnbindShaderResources();
    g_vulkan->SetTargets(0, nullptr, nullptr);
    GfxTextureObject* shown = swapChain.m_texture ? Object(swapChain.m_texture) : nullptr;
    if (!g_vulkan->EndFrame(shown, params.m_vSyncInterval ? GFXVK_PRESENT_VSYNC : GFXVK_PRESENT_IMMEDIATE))
        VulkanLogError("a frame's end");
    ++D3D11FrameCounter;
    // Here the CPU waits for the GPU to finish the frame before: the next begins as late as it can
    g_vulkan->BeginFrame();
    s_states.changed = true;
    m_constantBufferPool->ResetPool();
    GetReadyLevel();

    uint32 width, height;
    GetWindowSize(swapChain, width, height);
    if (shown && (shown->image.extent.width != width || shown->image.extent.height != height))
        MakeBackBuffer(swapChain);
    UpdateWindow();
    SetDeviceAccess(RTBlock::Flip, RTBlock::Render);
}

// By the window's thread, on a new size: the swap chain finds out by itself.
void CRenderDeviceVulkan::OnResizeSwapChainSurfaces() {}

EReadyLevel CRenderDeviceVulkan::GetReadyLevel() {
    m_readyLevel = gfxVk.lost                               ? EReadyLevel_LostDeviceAndReset
                   : m_mainWindow && IsIconic(m_mainWindow) ? EReadyLevel_NotReady
                                                            : EReadyLevel_Ready;
    return m_readyLevel;
}

bool CRenderDeviceVulkan::ResetDevice() {
    m_videoMode.iWidth = CRenderConfig::GetInstance()->GetResolutionX();
    m_videoMode.iHeight = CRenderConfig::GetInstance()->GetResolutionY();
    return true;  // the next Flip follows
}

bool CRenderDeviceVulkan::IsInFullscreen() {
    return m_isInFullscreen;
}
}  // namespace Device3D
