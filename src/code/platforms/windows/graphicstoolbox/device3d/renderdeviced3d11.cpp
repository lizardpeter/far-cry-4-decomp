#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"
#include "code/core/thread/critsection.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/framerecorder.h"
#include "code/graphicstoolbox/rendercaps.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderstatecachenative.h"
#include "external/directxtex/directxtex.h"

// The Direct3D 11 layer has no source path or line in the original's MAP: the file name is ours, the order the linker's.
class CConstantBufferPool {
public:
    void ResetPool();
};
namespace NomadMessageBox {
void SetExclusiveFullscreen(bool exclusive);
}

class CADLManager {  // AMD's display library
public:
    static void Initialize();
};
class CSystemDetectionHelper {
public:
    static void UpdateDxFutureLevel(uint32 major, uint32 minor);
};
extern "C" int NvAPI_Initialize();
int AtiQueryMgpuCount();
FC4_CRT void exit(int code);

extern "C" int oaIsRunning();
extern "C" void oaDisplayFrame(double frame);
extern "C" int atexit(void (*function)());
FC4_EXTERN_STATIC(int, gfx_D3D11DumpLiveObjects);  // a debug variable nothing acts on
FC4_EXTERN uint32 D3D11FrameCounter;               // frames presented

namespace Device3D {
FC4_EXTERN CCritSection lockSetRenderTarget;
FC4_EXTERN CCritSection lockSetDepthStencil;
// std::deque<ReUsePair, ...>::push_back (18018ABB0)
void PushBack(CRenderDeviceD3D11::SDeque* deque, const CRenderDeviceD3D11::ReUsePair& pair) __asm__(
    "?push_back@?$deque@UReUsePair@CRenderDeviceD3D11@Device3D@@V?$CMTSafeAllocator@UReUsePair@CRenderDeviceD3D11@Device3D@@"
    "VCMTSafeHeap@@@@@std@@QEAAXAEBUReUsePair@CRenderDeviceD3D11@Device3D@@@Z");
const uint32 wmToggledFullscreen = 0x793;  // WM_USER + 0x393; wParam: whether it is full screen now

// PrimitiveType::Enum to Direct3D's. 0 for those it doesn't have.
extern const D3D11_PRIMITIVE_TOPOLOGY primitiveTypeConverter[PrimitiveType::Count] __asm__("primitiveTypeConverter");
const D3D11_PRIMITIVE_TOPOLOGY primitiveTypeConverter[PrimitiveType::Count] = {
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST,
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP,
    D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED,
    D3D11_PRIMITIVE_TOPOLOGY_LINELIST,
    D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP,
    D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED,
    D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED,
    D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST,
    D3D11_PRIMITIVE_TOPOLOGY_4_CONTROL_POINT_PATCHLIST,
    D3D11_PRIMITIVE_TOPOLOGY_LINELIST_ADJ,
};

__forceinline uint32 GetVertexCount(PrimitiveType::Enum type, uint32 primitiveCount) {  // our name
    switch (type) {
        case PrimitiveType::TriangleList:
        case PrimitiveType::TrianglePatchList: return primitiveCount * 3;
        case PrimitiveType::TriangleStrip: return primitiveCount + 2;
        case PrimitiveType::LineList: return primitiveCount * 2;
        case PrimitiveType::LineStrip: return primitiveCount + 1;
        case PrimitiveType::QuadPatchList:
        case PrimitiveType::LineListAdjacency: return primitiveCount * 4;
        default: return 0;
    }
}

__forceinline EReadyLevel GetReadyLevelFromResult(HRESULT result) {  // our name
    switch (static_cast<uint32>(result)) {
        case 0: return EReadyLevel_Ready;
        case DXGI_STATUS_OCCLUDED: return EReadyLevel_NotReady;
        case DXGI_ERROR_DEVICE_RESET: return EReadyLevel_Reset;
        default: return EReadyLevel_LostDeviceAndReset;
    }
}

// 180177A20  (code/platforms/xenon/graphicstoolbox/device3d/device3dnative.cpp on the Xbox 360)
void CRenderDevice::SetDeviceAccess(RTBlock::Enum from, RTBlock::Enum to) {
    while (__sync_val_compare_and_swap(&ms_blockDeviceAccessCS, from, to) != from) {
    }
}

// 180177B00
const SVideoMode& CRenderDevice::GetVideoMode() const {
    return m_hasVideoModeOverride ? m_videoModeOverride : m_videoMode;
}

// 180177C80
void CRenderDeviceD3D11::_SetScissorTestEnabled(bool enabled) { m_scissorEnabled = enabled; }

// 180177C90
bool CRenderDeviceD3D11::_GetScissorTestEnabled() { return m_scissorEnabled; }

// 180177CA0
void CRenderDeviceD3D11::_GetScissorRect(int& left, int& top, int& right, int& bottom) {
    left = m_scissorRect.left;
    top = m_scissorRect.top;
    right = m_scissorRect.right;
    bottom = m_scissorRect.bottom;
}

// 180177CD0
bool CRenderDeviceD3D11::_GetUserClipPlaneEnabled() const { return m_userClipPlaneEnabled; }

// 180177CE0
IShaderParameterProvider* CRenderDeviceD3D11::_GetUserClipPlaneProvider() {
    return reinterpret_cast<IShaderParameterProvider*>(m_userClipPlaneProvider);
}

// 180177CF0
void CRenderDeviceD3D11::_SetViewport(uint32 x, uint32 y, uint32 width, uint32 height) {
    m_dirtyViewport = false;
    m_viewport.TopLeftX = static_cast<float>(x);
    m_viewport.TopLeftY = static_cast<float>(y);
    m_viewport.Width = static_cast<float>(width);
    m_viewport.Height = static_cast<float>(height);
}

// 180177D50
void CRenderDeviceD3D11::_GetViewport(uint32& x, uint32& y, uint32& width, uint32& height) {
    x = static_cast<uint32>(m_viewport.TopLeftX);
    y = static_cast<uint32>(m_viewport.TopLeftY);
    width = static_cast<uint32>(m_viewport.Width);
    height = static_cast<uint32>(m_viewport.Height);
}

// 180177D90
void CRenderDeviceD3D11::_GetDepthClipPlanes(float& minZ, float& maxZ) {
    minZ = m_viewport.MinDepth;
    maxZ = m_viewport.MaxDepth;
}

// 180177DB0
bool CRenderDeviceD3D11::LazyIsInFullscreen() { return m_isInFullscreen; }

// 180177DC0
bool CRenderDeviceD3D11::IsShaderModelSupported(uint32 major, uint32 minor) {
    const uint32 supported = m_shaderModelMajor - 6;  // feature level 11 is shader model 5, and so is 10
    return supported > major || (supported == major && m_shaderModelMinor >= minor);
}

// 180177DE0
bool CRenderDeviceD3D11::IsVirtualTextureSupported() {
    unsigned int support;
    if (GetD3D11Device()->CheckFormatSupport(DXGI_FORMAT_BC7_TYPELESS, &support) == E_FAIL ||
        !(support & D3D11_FORMAT_SUPPORT_TEXTURE2D))
        return false;
    return m_dedicatedVideoMemory >= 0x80000000;
}

// 180177E30
ID3D11Device* CRenderDeviceD3D11::GetD3D11Device() { return m_d3dDevice; }

// 180177E40
ID3D11DeviceContext* CRenderDeviceD3D11::GetD3D11ImmediateDeviceContext() { return g_d3dImmediateContext; }

// The one device object and the guard of its initialization: the original's function-local static.
extern __declspec(dllimport) IDeviceObject
    s_deviceObject __asm__("?sDeviceObject@?1??GetDeviceObject@Device3D@@YAAEAVIDeviceObject@2@XZ@4V32@A");
extern __declspec(dllimport) unsigned int s_deviceObjectGuard __asm__(
    "?$S2@?1??GetDeviceObject@Device3D@@YAAEAVIDeviceObject@2@XZ@4IA");

// 180179020
IDeviceObject& GetDeviceObject() {
    if (!(s_deviceObjectGuard & 1)) {
        s_deviceObjectGuard |= 1;
        s_deviceObject.m_device = CRenderDevice::GetInstance();
    }
    return s_deviceObject;
}

// 180179050
void CRenderDeviceD3D11::_Clear(const uint32 flags, const ndVec4f& color, float depth, uint32 stencil) {
    m_clearFlags = flags;
    m_hasPendingClear = flags != 0;
    m_clearColor = color;
    m_clearStencil = static_cast<unsigned char>(stencil);
    m_clearDepth = depth;
}

// 180179080
void CRenderDeviceD3D11::_SetScissorRect(int left, int top, int right, int bottom) {
    m_scissorRect.top = top;
    m_scissorRect.left = left;
    m_scissorRect.bottom = bottom;
    m_scissorRect.right = right;
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->RSSetScissorRects(1, &m_scissorRect);
}

// The plane that clips nothing.
__forceinline ndVec4f GetDisabledUserClipPlane() {  // our name
    ndVec4f plane;
    plane.x = plane.y = plane.z = 0.0f;
    plane.w = 1.0f;
    return plane;
}

// 1801790D0
void CRenderDeviceD3D11::_SetUserClipPlaneEnabled(bool enabled) {
    m_userClipPlaneEnabled = enabled;
    m_userClipPlaneProvider->SetUserClipPlane(enabled ? m_userClipPlane : GetDisabledUserClipPlane());
}

// 180179120
void CRenderDeviceD3D11::_SetUserClipPlane(const ndVec4f& plane) {
    m_userClipPlane = plane;
    m_userClipPlaneProvider->SetUserClipPlane(m_userClipPlaneEnabled ? m_userClipPlane : GetDisabledUserClipPlane());
}

// 180179170
ndVec4f CRenderDeviceD3D11::_GetUserClipPlane() const { return m_userClipPlane; }

// 180179180
void CRenderDeviceD3D11::UpdateViewport() {
    D3D11_VIEWPORT viewport;
    viewport.TopLeftX = m_viewportOffset[0] + m_viewport.TopLeftX;
    viewport.TopLeftY = m_viewportOffset[1] + m_viewport.TopLeftY;
    viewport.Width = m_viewportOffset[2] + m_viewport.Width;
    viewport.Height = m_viewportOffset[3] + m_viewport.Height;
    viewport.MinDepth = m_viewport.MinDepth;
    viewport.MaxDepth = m_viewport.MaxDepth;
    SStateCache* stateCache = GetStateCache();
    stateCache->SetViewport(0, viewport);
    stateCache->SetViewport(1, viewport);  // the other three stay empty
}

// 180179280
void CRenderDeviceD3D11::SetViewportOffset(float x, float y, float width, float height) {
    m_viewportOffset[0] = x;
    m_viewportOffset[1] = y;
    m_viewportOffset[3] = height;
    m_viewportOffset[2] = width;
}

// 1801792B0
void CRenderDeviceD3D11::_SetDepthClipPlanes(float minZ, float maxZ) {
    m_viewport.MinDepth = minZ;
    m_viewport.MaxDepth = maxZ;
    if (m_hasBegunFrame)
        UpdateViewport();  // for the next pass: nothing is set on the context
}

// 1801792E0
void CRenderDeviceD3D11::GetViewportOffset(float& x, float& y, float& width, float& height) {
    x = m_viewportOffset[0];
    y = m_viewportOffset[1];
    width = m_viewportOffset[2];
    height = m_viewportOffset[3];
}

// 180179310
void CRenderDeviceD3D11::SetupVideoMode(uint32 width, uint32 height, uint32 refreshRate,
                                        const CPlatformContext& context, MultiSampleType::Enum, unsigned int) {
    // The largest width and the largest height of any display: not always one display's.
    uint32 desktopWidth = 1, desktopHeight = 1;
    DISPLAY_DEVICEA display;
    uint32 index = 0;
    display.cb = sizeof(display);
    while (EnumDisplayDevicesA(nullptr, index, &display, 0)) {
        if (display.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) {
            DEVMODEA settings;
            settings.dmSize = sizeof(settings);
            settings.dmDriverExtra = 0;
            EnumDisplaySettingsA(display.DeviceName, ENUM_CURRENT_SETTINGS, &settings);
            if (desktopWidth <= settings.dmPelsWidth)
                desktopWidth = settings.dmPelsWidth;
            if (desktopHeight <= settings.dmPelsHeight)
                desktopHeight = settings.dmPelsHeight;
        }
        ++index;
        display.cb = sizeof(display);
    }

    NomadMessageBox::SetExclusiveFullscreen(context.m_fullscreen);
    if (context.m_fullscreen) {
        m_useWindowSize = false;
        m_videoMode.fAspectRatio = context.m_aspectRatio;
    } else {
        if (context.m_useDesktopResolution) {
            m_useWindowSize = true;
            width = desktopWidth;
            height = desktopHeight;
        } else {
            m_useWindowSize = false;
        }
        m_videoMode.fAspectRatio = static_cast<float>(width) / static_cast<float>(height);
    }
    m_videoMode.iWidth = width;
    m_videoMode.iHeight = height;

    HWND window = m_swapChainDesc.OutputWindow;
    m_swapChainDesc.BufferDesc.Width = width;
    m_swapChainDesc.BufferDesc.Height = height;
    m_swapChainDesc.BufferDesc.RefreshRate.Numerator = refreshRate;
    m_swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
    m_swapChainDesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    m_swapChainDesc.BufferDesc.ScanlineOrdering = 0;
    m_swapChainDesc.BufferDesc.Scaling = 0;
    m_swapChainDesc.SampleDesc.Count = 1;
    m_swapChainDesc.SampleDesc.Quality = 0;
    m_swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT | DXGI_USAGE_BACK_BUFFER;
    m_swapChainDesc.BufferCount = CRenderConfig::GetInstance()->m_useTrippleBuffering ? 2 : 1;
    m_swapChainDesc.OutputWindow = window ? window : context.m_viewWindow;
    m_swapChainDesc.Windowed = !context.m_fullscreen;
    m_swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    m_swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
}

// 180179520
void CRenderDeviceD3D11::SetupMultisampling(uint32, uint32, const CPlatformContext&,
                                            MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    m_multiSampleType = multiSampleType;
    m_multiSampleQuality = multiSampleQuality;
    if (multiSampleType == MultiSampleType::None)
        return;

    unsigned int sampleCount = 1;
    switch (multiSampleType) {
        case MultiSampleType::Samples2: sampleCount = 2; break;
        case MultiSampleType::Samples4: sampleCount = 4; break;
        case MultiSampleType::Samples8: sampleCount = 8; break;
        case MultiSampleType::Samples16: sampleCount = 16; break;
        default: break;
    }
    unsigned int levels = 0;
    if (m_d3dDevice->CheckMultisampleQualityLevels(m_swapChainDesc.BufferDesc.Format, sampleCount, &levels) >= 0) {
        unsigned int depthLevels = 0;
        m_d3dDevice->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, sampleCount, &depthLevels);
        if (levels >= depthLevels)
            levels = depthLevels;
    }
    if (multiSampleQuality < levels) {
        m_swapChainDesc.SampleDesc.Count = sampleCount;
        m_swapChainDesc.SampleDesc.Quality = multiSampleQuality;
        m_sampleCount = sampleCount;
    }
}

// 180179630
void CRenderDeviceD3D11::_ResetStreamSource(uint32 stream) {
    {
        IDeviceObject& device = GetDeviceObject();
        GetStateCache()->SetVBFast(device, stream, nullptr, 0, 0, false);
    }
    IDeviceObject& device = GetDeviceObject();
    SStateCache* stateCache = GetStateCache();
    ID3D11ShaderResourceView* none = nullptr;
    if (stateCache->m_vertexShader.m_shaderResourceViews[stream] != none) {
        device.GetD3D11DeviceContext()->VSSetShaderResources(stream, 1, &none);
        stateCache->m_vertexShader.m_shaderResourceViews[stream] = none;
    }
}

// 180179780
void CRenderDeviceD3D11::_SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) {
    if (m_renderTargets[index] == surface)
        return;
    m_dirtyViewport = true;
    lockSetRenderTarget.Lock();
    m_renderTargets[index] = surface;
    lockSetRenderTarget.Unlock();
    if (m_renderTargets[index]) {
        D3D11_TEXTURE2D_DESC desc;
        m_renderTargets[index]->m_texture->GetNativeTexture()->GetDesc(&desc);
        m_sampleCount = desc.SampleDesc.Count;
    }
}

// 180179850
void CRenderDeviceD3D11::_SetDepthStencil(CSmartPtr<CSurface> surface) {
    if (m_depthStencil == surface)
        return;
    if (m_depthStencil)
        m_dirtyViewport = true;
    lockSetDepthStencil.Lock();
    m_depthStencil = surface;
    lockSetDepthStencil.Unlock();
    if (m_depthStencil) {
        D3D11_TEXTURE2D_DESC desc;
        m_depthStencil->m_texture->GetNativeTexture()->GetDesc(&desc);
        m_sampleCount = desc.SampleDesc.Count;
    }
}

// 180179920
CSmartPtr<CSurface> CRenderDeviceD3D11::_GetRenderTarget(uint32 index) { return m_renderTargets[index]; }

// 180179940
CSmartPtr<CSurface> CRenderDeviceD3D11::_GetDepthStencil() { return m_depthStencil; }

// 180179000
void CRenderDeviceD3D11::ResolveDepth(CSmartPtr<CSurface>, CTexture*) {}

// 180179960
void CRenderDeviceD3D11::ResolveDepth(CSmartPtr<CSurface> dest) { ResolveDepth(dest->m_texture); }

// 1801799A0
void CRenderDeviceD3D11::ResolveDepth(CTexture* dest) { ResolveDepth(m_depthStencil, dest); }

// 1801799D0
void CRenderDeviceD3D11::CopyResource(CTexture* dest, CTexture* source) {
    if (source && dest)
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(dest->m_nativeResource,
                                                                             source->m_nativeResource);
}

class CStructuredBufferTypeless {  // partial
public:
    unsigned char unk_0[0xc];
    uint32 m_stride;
    ID3D11Buffer* m_buffer;
};

// 180179A20
void CRenderDeviceD3D11::Copy(CStructuredBufferTypeless* dest, CStructuredBufferTypeless* source) {
    if (source && dest)
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(dest->m_buffer, source->m_buffer);
}

// 180179A70
void CRenderDeviceD3D11::CopySubResource(CStructuredBufferTypeless* dest, unsigned int destOffset,
                                         CStructuredBufferTypeless* source) {
    if (source && dest)
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopySubresourceRegion(dest->m_buffer, 0, destOffset, 0,
                                                                                      0, source->m_buffer, 0, nullptr);
}

// 180179AF0
void CRenderDeviceD3D11::UpdateSubResource(CStructuredBufferTypeless* dest, unsigned int offset, const void* data,
                                           unsigned int size) {
    if (data && dest) {
        const D3D11_BOX box = {offset, 0, 0, offset + size, 1, 1};
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->UpdateSubresource(dest->m_buffer, 0, &box, data, size,
                                                                                  0);
    }
}

// 180179B90
void CRenderDeviceD3D11::Update(ID3D11Texture2D* dest, ID3D11Texture2D* source, const STextureUpdateDesc& destDesc,
                                const STextureUpdateDesc& sourceDesc, bool) {
    if (!destDesc.m_useMipLevel && !sourceDesc.m_useMipLevel) {
        // The rectangles and faces count for nothing here.
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopyResource(dest, source);
        return;
    }
    D3D11_TEXTURE2D_DESC destTexture, sourceTexture;
    dest->GetDesc(&destTexture);
    source->GetDesc(&sourceTexture);

    D3D11_BOX box;
    if (sourceDesc.m_useRect) {
        box.left = sourceDesc.m_rectLeft;
        box.top = sourceDesc.m_rectTop;
        box.front = 0;
        box.right = sourceDesc.m_rectRight;
        box.bottom = sourceDesc.m_rectBottom;
        box.back = 1;
    }
    const uint32 sourceFace = sourceTexture.MiscFlags & D3D11_RESOURCE_MISC_TEXTURECUBE ? sourceDesc.m_cubeFace : 0;
    const uint32 sourceMip = sourceDesc.m_useMipLevel ? sourceDesc.m_mipLevel : 0;
    const uint32 destY = destDesc.m_useRect ? destDesc.m_rectTop : 0;
    const uint32 destX = destDesc.m_useRect ? destDesc.m_rectLeft : 0;
    const uint32 destFace = destTexture.MiscFlags & D3D11_RESOURCE_MISC_TEXTURECUBE ? destDesc.m_cubeFace : 0;
    const uint32 destMip = destDesc.m_useMipLevel ? destDesc.m_mipLevel : 0;
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopySubresourceRegion(
        dest, destMip + destFace * destTexture.MipLevels, destX, destY, 0, source,
        sourceMip + sourceFace * sourceTexture.MipLevels, sourceDesc.m_useRect ? &box : nullptr);
}

// 180179D50  Runs on the thread that presents, once a frame: the window's own thread has to answer each of these calls.
void CRenderDeviceD3D11::UpdateIsBorderless() {
    const bool isFullscreen = CRenderConfig::GetInstance()->m_startFullscreen != 0;
    if (!isFullscreen && m_canChangeWindowStyle) {
        const bool isBorderless = CRenderConfig::GetInstance()->m_borderless != 0;
        const HWND window = m_mainWindow;
        const uint32 style = GetWindowLongA(window, GWL_STYLE);
        const uint32 exStyle = GetWindowLongA(window, GWL_EXSTYLE);
        if (m_mustResizeWindow) {  // the frame after the style changed
            uint32 width = CRenderConfig::GetInstance()->GetWindowResolutionX();
            uint32 height = CRenderConfig::GetInstance()->GetWindowResolutionY();
            if (!isBorderless) {
                RECT rect;
                rect.left = rect.top = 0;
                rect.right = width;
                rect.bottom = height;
                AdjustWindowRectEx(&rect, style, 0, exStyle);
                const uint32 windowWidth = rect.right - rect.left;
                width = windowWidth < CRenderCaps::GetMonitorResolutionX() ? windowWidth
                                                                           : CRenderCaps::GetMonitorResolutionX();
                const uint32 windowHeight = rect.bottom - rect.top;
                height = windowHeight < CRenderCaps::GetMonitorResolutionY() ? windowHeight
                                                                             : CRenderCaps::GetMonitorResolutionY();
            }
            uint32 x = 0, y = 0;  // of the primary display
            if (!isBorderless) {
                MONITORINFO monitor;
                monitor.cbSize = sizeof(monitor);
                GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
                const uint32 monitorWidth = monitor.rcMonitor.right - monitor.rcMonitor.left;
                const uint32 monitorHeight = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
                if (monitorWidth > width)
                    x = (monitorWidth - width) / 2;
                if (monitorHeight > height)
                    y = (monitorHeight - height) / 2;
            }
            SetWindowPos(window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
            m_mustResizeWindow = false;
        }
        if (isBorderless != m_wasBorderless || m_wasFullscreen) {
            uint32 newStyle, newExStyle;
            if (isBorderless) {
                newExStyle = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE | WS_EX_TOPMOST;
                newStyle = WS_POPUP | WS_VISIBLE;
            } else {
                newExStyle = WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE;
                newStyle = WS_VISIBLE | (WS_OVERLAPPEDWINDOW & ~(WS_SIZEBOX | WS_MAXIMIZEBOX));
            }
            SetWindowLongA(window, GWL_STYLE, newStyle);
            SetWindowLongA(window, GWL_EXSTYLE, newExStyle);
            m_mustResizeWindow = true;
            m_wasBorderless = isBorderless;
        }
    }
    m_wasFullscreen = isFullscreen;
}

// 180179F90
void CRenderDeviceD3D11::_ApplyRenderStatesDynamicOnly(uint64, const CRenderStates&,
                                                       const CRenderStatesDynamicValues& values) {
    GetStateCache()->SetBlendFactor(values.m_blendFactor);
    GetStateCache()->SetStencilRef(values.m_stencilRef);
}

// 18017A030
ID3D11DeviceContext* CRenderDeviceD3D11::_GetD3D11DeviceContext() {
    return m_useDeferredContext ? m_d3dDeferredContext : g_d3dImmediateContext;
}

// 18017A050
void CRenderDeviceD3D11::Unmap(ID3D11Buffer* buffer, unsigned int subresource) {
    D3D11_BUFFER_DESC desc;
    buffer->GetDesc(&desc);  // not used: a check compiled out
    GetD3D11ImmediateDeviceContext()->Unmap(buffer, subresource);
}

// 18017A0A0
void CRenderDeviceD3D11::Unmap(ID3D11Texture2D* texture, unsigned int subresource) {
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    GetD3D11ImmediateDeviceContext()->Unmap(texture, subresource);
}

// 18017CE20
void CRenderDeviceD3D11::OnResizeSwapChainSurfaces() {
    for (unsigned int i = 0; i < m_swapChains.Size(); ++i) {
        CSwapChain& swapChain = m_swapChains[i];
        if (!swapChain.m_window || !swapChain.m_refcount || !swapChain.m_swapChain)
            continue;
        // DXGI refuses this while the back buffer is referenced, as m_texture and m_surface do. The result is ignored.
        swapChain.m_swapChain->ResizeBuffers(CRenderConfig::GetInstance()->m_useTrippleBuffering ? 2 : 1, 0, 0,
                                             DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);
    }
}

// 18017CED0
void CRenderDeviceD3D11::_DrawPrimitive(const PrimitiveType::Enum type, uint32 startVertex, uint32 primitiveCount) {
    GetStateCache()->SetPrimitiveTopology(primitiveTypeConverter[type]);
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->Commit(device);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->Draw(GetVertexCount(type, primitiveCount), startVertex);
}

// 18017D010
void CRenderDeviceD3D11::_DrawIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32, uint32,
                                               uint32 startIndex, uint32 primitiveCount) {
    GetStateCache()->SetPrimitiveTopology(primitiveTypeConverter[type]);
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->Commit(device);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->DrawIndexed(GetVertexCount(type, primitiveCount),
                                                                        startIndex, baseVertex);
}

// 18017D170
void CRenderDeviceD3D11::_DrawInstancedIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32,
                                                        uint32, uint32 startIndex, uint32 primitiveCount,
                                                        uint32 instanceCount) {
    GetStateCache()->SetPrimitiveTopology(primitiveTypeConverter[type]);
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->Commit(device);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->DrawIndexedInstanced(
        GetVertexCount(type, primitiveCount), instanceCount, startIndex, baseVertex, 0);
}

// 18017D2E0
void CRenderDeviceD3D11::_DrawInstancedPrimitive(const PrimitiveType::Enum type, uint32 primitiveCount,
                                                 uint32 instanceCount, uint32 startVertex) {
    GetStateCache()->SetPrimitiveTopology(primitiveTypeConverter[type]);
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->Commit(device);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->DrawInstanced(GetVertexCount(type, primitiveCount),
                                                                          instanceCount, startVertex, 0);
}

// 18017D430
void CRenderDeviceD3D11::_Dispatch(uint32 x, uint32 y, uint32 z) {
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->Commit(device);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->Dispatch(x, y, z);
}

// 18017D4C0
void CRenderDeviceD3D11::_BeginComputeShader() {
    uint32 x, y, width, height;
    _GetViewport(x, y, width, height);
    for (uint32 i = 0; i < 5; ++i)
        _SetRenderTarget(i, CSmartPtr<CSurface>(InvalidSurfaceHandle));
    _SetDepthStencil(CSmartPtr<CSurface>(InvalidSurfaceHandle));
    _SetViewport(x, y, width, height);
    _BeginFrame();
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->EnterComputeShaderMode(device);
}

// 18017D5C0
void CRenderDeviceD3D11::Resolve(CSmartPtr<CSurface> source, CTexture* dest, unsigned int x, unsigned int y) {
    CRenderStats::Increment(CRenderStats::GetInstance()->m_resolveCount);
    if (source->m_texture->m_isMultiSampled) {
        D3D11_TEXTURE2D_DESC desc;
        dest->GetNativeTexture()->GetDesc(&desc);
        desc.Format = GetShaderResourceFormat(GetSurfaceFormat(dest->m_nativeFormat));
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->ResolveSubresource(
            dest->m_nativeResource, 0, source->m_texture->m_nativeResource, 0, desc.Format);
    } else {
        D3D11_BOX box;
        box.left = static_cast<unsigned int>(m_viewport.TopLeftX);
        box.top = static_cast<unsigned int>(m_viewport.TopLeftY);
        box.front = 0;
        box.right = static_cast<unsigned int>(m_viewport.Width) + box.left;
        box.bottom = static_cast<unsigned int>(m_viewport.Height) + box.top;
        box.back = 1;
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopySubresourceRegion(
            dest->m_nativeResource, 0, x, y, 0, source->m_texture->m_nativeResource, 0, &box);
    }
}

// 18017D790  A volume's "slice" is a depth, an array's or cube's a subresource.
void CRenderDeviceD3D11::CopySubResource(CTexture* dest, unsigned int destMip, unsigned int destSlice,
                                         unsigned int destX, unsigned int destY, unsigned int destZ, CTexture* source,
                                         unsigned int sourceMip, unsigned int sourceSlice) {
    const uint32 sourceMips = source->GetNbMips();
    const uint32 destMips = dest->GetNbMips();
    D3D11_BOX box;
    const D3D11_BOX* region = nullptr;
    if (source->m_isVolume) {
        D3D11_TEXTURE3D_DESC desc;
        source->GetNativeVolumeTexture()->GetDesc(&desc);
        box.left = 0;
        box.top = 0;
        box.front = sourceSlice;
        box.right = desc.Width;
        box.bottom = desc.Height;
        box.back = sourceSlice + 1;
        region = &box;
        sourceSlice = 0;
    }
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->CopySubresourceRegion(
        dest->m_nativeResource, destMip + destMips * destSlice, destX, destY, destZ, source->m_nativeResource,
        sourceMips * sourceSlice + sourceMip, region);
}

// 180180880
EReadyLevel CRenderDeviceD3D11::GetReadyLevel() {
    EReadyLevel level = m_readyLevel;
    if (level != EReadyLevel_Ready) {
        for (CSwapChain* swapChain = m_swapChains.Begin(); swapChain != m_swapChains.End(); ++swapChain) {
            if (swapChain->m_swapChain) {
                level = GetReadyLevelFromResult(swapChain->m_swapChain->Present(0, DXGI_PRESENT_TEST));
                if (level != EReadyLevel_Ready)
                    break;
            }
        }
    }
    if (level != m_readyLevel) {
        if (level == EReadyLevel_LostDeviceAndReset)
            m_d3dDevice->GetDeviceRemovedReason();
        m_readyLevel = level;
    }
    return m_readyLevel;
}

// 180180980
void CRenderDeviceD3D11::_EndComputeShader() {
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->ExitComputeShaderMode(device);
    _EndFrame();
}

// 1801809E0
void CRenderDeviceD3D11::_ResolveColor(CSmartPtr<CSurface> surface, uint32 renderTarget, bool) {
    CSmartPtr<CSurface> source = m_renderTargets[renderTarget];
    Resolve(source, surface->m_texture, static_cast<unsigned int>(m_viewport.TopLeftX),
            static_cast<unsigned int>(m_viewport.TopLeftY));
}

// 180180A80
void CRenderDeviceD3D11::_ResolveColor(CTexture* texture, uint32 renderTarget, bool) {
    CSmartPtr<CSurface> source = m_renderTargets[renderTarget];
    Resolve(source, texture, static_cast<unsigned int>(m_viewport.TopLeftX),
            static_cast<unsigned int>(m_viewport.TopLeftY));
}

// 180184830
void CRenderDeviceD3D11::_UnbindShaderResources() {
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->CommitDefaultState(device);
}

// Unbinds everything, changes the mode, and tells the window (our name: twice inlined).
__forceinline void CRenderDeviceD3D11::SetFullscreen(CSwapChain& swapChain, bool fullscreen) {
    if (CRenderDevice::GetInstance()->_GetD3D11DeviceContext()) {
        IDeviceObject& device = GetDeviceObject();
        GetStateCache()->CommitDefaultState(device);
    }
    if (swapChain.m_swapChain)
        swapChain.m_swapChain->SetFullscreenState(fullscreen, nullptr);
    if (m_mainWindow)
        PostMessageA(m_mainWindow, wmToggledFullscreen, fullscreen, 0);
    m_isInFullscreen = fullscreen;
}

// 180184880
bool CRenderDeviceD3D11::ResetDevice() {
    const uint32 width = CRenderConfig::GetInstance()->GetResolutionX();
    const uint32 height = CRenderConfig::GetInstance()->GetResolutionY();
    m_swapChainDesc.BufferDesc.Width = width;
    m_swapChainDesc.BufferDesc.Height = height;
    m_videoMode.iHeight = height;
    m_videoMode.iWidth = width;
    m_swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
    m_swapChainDesc.BufferDesc.RefreshRate.Numerator = CRenderConfig::GetInstance()->m_refreshRate;

    DXGI_MODE_DESC mode;
    mode.Width = CRenderConfig::GetInstance()->GetWindowResolutionX();
    mode.Height = CRenderConfig::GetInstance()->GetWindowResolutionY();
    mode.RefreshRate.Numerator = CRenderConfig::GetInstance()->m_refreshRate;
    mode.RefreshRate.Denominator = 1;
    mode.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    mode.ScanlineOrdering = 0;
    mode.Scaling = 0;
    for (unsigned int i = 0; i < m_swapChains.Size(); ++i) {
        if (m_swapChains[i].m_swapChain)
            m_swapChains[i].m_swapChain->ResizeTarget(&mode);
    }

    CSwapChain& main = m_swapChains[0];
    if (main.m_swapChain) {
        const bool fullscreen = CRenderConfig::GetInstance()->m_startFullscreen != 0;
        if (m_isInFullscreen != fullscreen)
            SetFullscreen(main, fullscreen);
    }
    return true;
}

// 180184A30  Follows a change made behind the game's back, as DXGI's own Alt+Enter does.
void CRenderDeviceD3D11::UpdateIsInFullscreen() {
    if (m_useWindowSize) {
        m_isInFullscreen = false;
        return;
    }
    CSwapChain& main = m_swapChains[0];
    if (!main.m_swapChain)
        return;
    bool fullscreen = false;
    int state = 0;
    IDXGIOutput* output = nullptr;
    if (main.m_swapChain->GetFullscreenState(&state, &output) == 0) {
        if (output)
            output->Release();
        fullscreen = state == 1;
    }
    if (m_isInFullscreen != fullscreen) {
        SetFullscreen(main, fullscreen);
        CRenderConfig::GetInstance()->m_startFullscreen = fullscreen;
    }
}

// 180185480
bool CRenderDeviceD3D11::IsInFullscreen() {
    UpdateIsInFullscreen();
    return m_isInFullscreen;
}

// 180188070
unsigned int CRenderDeviceD3D11::GetNumberOfSamples() const { return m_sampleCount; }

// 180188080
bool CRenderDeviceD3D11::IsMultithreadingSupported() { return m_driverCommandLists; }

// 180188090
bool CRenderDeviceD3D11::IsConcurrentCreatesSupported() { return m_driverConcurrentCreates; }

// 1801880A0, both
bool CRenderDeviceD3D11::IsUAVSupported() { return m_shaderModelMajor >= 11; }
bool CRenderDeviceD3D11::IsBC6BC7TextureSupported() { return m_shaderModelMajor >= 11; }

// 1801880B0
void CRenderDeviceD3D11::ReInitialize(uint32 width, uint32 height, uint32 refreshRate, const CPlatformContext& context,
                                      MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    m_canChangeWindowStyle = context.m_canChangeWindowStyle && !context.m_isEditor;
    IsInFullscreen();
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->CommitDefaultState(device);
    SetupVideoMode(width, height, refreshRate, context, multiSampleType, multiSampleQuality);
    SetupMultisampling(width, height, context, multiSampleType, multiSampleQuality);
    DetectMultiMonitorAndWidescreen(context);
}

// 1801897C0
void CRenderDeviceD3D11::Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                                    MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    m_canChangeWindowStyle = context.m_canChangeWindowStyle && !context.m_isEditor;
    while (!context.m_hWnd) {
        __asm__ volatile("");  // the original hangs too: nothing can change it
    }

    CreateDXGIFactory(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&m_dxgiFactory));
    IDXGIAdapter* adapter = nullptr;  // the first one, never released
    m_dxgiFactory->EnumAdapters(0, &adapter);
    DXGI_ADAPTER_DESC adapterDesc;
    adapter->GetDesc(&adapterDesc);
    m_isATI = adapterDesc.VendorId == 0x1002;
    m_isNVIDIA = adapterDesc.VendorId == 0x10de;
    m_dedicatedVideoMemory = adapterDesc.DedicatedVideoMemory;
    const struct {
        unsigned int m_vendor, m_device;
    } limitedAdapters[] = {{0x10de, 0x1200}, {0x10de, 0x1201}, {0x10de, 0x1202}, {0x10de, 0x1251}, {0x10de, 0x1088}};
    bool isLimited = false;  // GeForce GTX 560s and the GTX 590
    for (const auto& limited : limitedAdapters) {
        if (limited.m_vendor == adapterDesc.VendorId && limited.m_device == adapterDesc.DeviceId)
            isLimited = true;
    }
    if (NvAPI_Initialize() == 0)
        m_isNvAPIInitialized = true;
    CADLManager::Initialize();

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL level;
    if (D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels, 3, D3D11_SDK_VERSION, &m_d3dDevice, &level,
                          &g_d3dImmediateContext) < 0) {
        exit(-1);
    }
    switch (level) {
    case D3D_FEATURE_LEVEL_10_0:
        m_shaderModelMajor = 10;
        m_shaderModelMinor = 0;
        isLimited = true;
        break;
    case D3D_FEATURE_LEVEL_10_1:
        m_shaderModelMajor = 10;
        m_shaderModelMinor = 1;
        isLimited = true;
        break;
    case D3D_FEATURE_LEVEL_11_0:
        m_shaderModelMajor = 11;
        m_shaderModelMinor = 0;
        break;
    }
    CSystemDetectionHelper::UpdateDxFutureLevel(m_shaderModelMajor, m_shaderModelMinor);
    if (isLimited)
        CRenderConfig::GetInstance()->UpdateLimitsQuality(ndString("compute"));

    m_d3dDevice->CreateDeferredContext(0, &m_d3dDeferredContext);
    m_forcedGpuCount = context.m_gpuCount;
    m_gpuCount = context.m_gpuCount > 1 ? context.m_gpuCount : 1;
    DetectSLI(m_d3dDevice);
    if (!m_forcedGpuCount && m_isATI) {
        const int count = AtiQueryMgpuCount();
        m_gpuCount = count < 1 ? 1 : count;
    }

    CRenderCaps::SetInstance(new CRenderCaps);
    if (context.m_detectResolutions)
        CRenderCaps::GetInstance()->FetchCaps(context);
    SetupVideoMode(width, height, refreshRate, context, multiSampleType, multiSampleQuality);
    DetectMultiMonitorAndWidescreen(context);
    m_dirtyViewport = true;
    m_renderTargets[0] = nullptr;
    m_depthStencil = nullptr;
    SetupMultisampling(width, height, context, multiSampleType, multiSampleQuality);
    m_maxFrameInQueueForGPU = EDynamicBuffer_Single;

    m_mainWindow = context.m_hWnd;
    m_viewWindow = context.m_viewWindow;
    m_dxgiFactory->MakeWindowAssociation(m_mainWindow, DXGI_MWA_NO_PRINT_SCREEN);  // Alt+Enter stays DXGI's
    if (context.m_viewWindow || context.m_useDesktopResolution) {
        if (context.m_fullscreen)
            ShowWindow(context.m_hWnd, SW_SHOW);
    }
    if (!context.m_useDesktopResolution)
        GetSwapChain(context.m_viewWindow);
    m_isInFullscreen = context.m_fullscreen;
    m_initialized = true;
    m_scissorEnabled = false;
    if (m_readyLevel != EReadyLevel_Ready)
        m_readyLevel = EReadyLevel_Ready;

    D3D11_FEATURE_DATA_THREADING threading = {};
    GetD3D11Device()->CheckFeatureSupport(D3D11_FEATURE_THREADING, &threading, sizeof(threading));
    m_driverConcurrentCreates = threading.DriverConcurrentCreates == 1;
    m_driverCommandLists = threading.DriverCommandLists == 1;
}

// 18018AFE0
void CRenderDeviceD3D11::_ApplyRenderStates(uint64 id, const CRenderStates& states, uint32) {
    const CRenderStatesNativeObjects& native = m_renderStateCache->GetRenderStatesNative(id, states);
    com_ptr<ID3D11BlendState> blendState = native.m_blendState;
    com_ptr<ID3D11DepthStencilState> depthStencilState = native.m_depthStencilState;
    com_ptr<ID3D11RasterizerState> rasterizerState = native.m_rasterizerState;
    if (blendState)
        GetStateCache()->SetBlendState(blendState);
    if (depthStencilState)
        GetStateCache()->SetDepthStencilState(depthStencilState);
    if (rasterizerState)
        GetStateCache()->SetRasterizerState(rasterizerState);
    blendState.Release();
    depthStencilState.Release();
    rasterizerState.Release();
}

// 18018BC90
void CRenderDeviceD3D11::FlushRenderTargetAndDepthStencil() {
    for (unsigned int i = 0; i < 5; ++i) {
        ID3D11RenderTargetView* view = m_renderTargets[i] ? m_renderTargets[i]->GetRenderTargetView() : nullptr;
        GetStateCache()->SetRenderTargetView(i, view);  // all five count, set or not
    }
    ID3D11DepthStencilView* view = nullptr;
    if (m_depthStencil)
        view = m_depthStencil->m_isReadOnly ? m_depthStencil->m_texture->GetDepthStencilReadOnlyView()
                                            : m_depthStencil->m_texture->GetDepthStencilView();
    GetStateCache()->m_depthStencilView = view;
}

// 18018BE10
void CRenderDeviceD3D11::_BeginFrame() {
    _UnbindShaderResources();
    m_hasBegunFrame = true;
    FlushRenderTargetAndDepthStencil();
    UpdateViewport();
    if (m_hasPendingClear) {
        m_hasPendingClear = false;
        for (int i = 0; i < 5; ++i) {
            if (m_renderTargets[i] && (m_clearFlags & ClearMode::ColorBuffer)) {
                CRenderStats::Increment(CRenderStats::GetInstance()->m_colorClearCount);
                CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->ClearRenderTargetView(
                    m_renderTargets[i]->GetRenderTargetView(), &m_clearColor.x);
            }
        }
        const uint32 depthStencilFlags = m_clearFlags & (ClearMode::ZBuffer | ClearMode::StencilBuffer);
        if (m_depthStencil && depthStencilFlags) {
            CRenderStats::Increment(CRenderStats::GetInstance()->m_depthClearCount);
            ID3D11DeviceContext* context = CRenderDevice::GetInstance()->_GetD3D11DeviceContext();
            CTexture* texture = m_depthStencil->m_texture;
            context->ClearDepthStencilView(
                m_depthStencil->m_isReadOnly ? texture->GetDepthStencilReadOnlyView() : texture->GetDepthStencilView(),
                depthStencilFlags, m_clearDepth, m_clearStencil);
        }
    }
    IDeviceObject& device = GetDeviceObject();
    GetStateCache()->CommitRTVDSVVP(device);
}

// 18018BFC0  A texture to write a mip level through, mapped. One the GPU is done with, or a new one.
ID3D11Texture2D* CRenderDeviceD3D11::FindStagingTexture(D3D11_MAPPED_SUBRESOURCE& mapped, const D3D11_TEXTURE2D_DESC& desc) {
    if (m_stagingTextures.m_size) {
        const uint64 end = m_stagingTextures.m_offset + m_stagingTextures.m_size;
        for (uint64 i = m_stagingTextures.m_offset; i != end; ++i) {
            const ReUsePair* pair = static_cast<ReUsePair*>(m_stagingTextures.Get(i));
            ID3D11Texture2D* texture = pair->m_texture;
            const D3D11_TEXTURE2D_DESC& other = pair->m_desc;
            if (other.Width == desc.Width && other.Height == desc.Height && other.MipLevels == desc.MipLevels &&
                other.ArraySize == desc.ArraySize && other.Format == desc.Format &&
                other.SampleDesc.Count == desc.SampleDesc.Count && other.SampleDesc.Quality == desc.SampleDesc.Quality &&
                other.MiscFlags == desc.MiscFlags &&
                Map<ID3D11Texture2D, D3D11_TEXTURE2D_DESC>(texture, 0, D3D11_MAP_WRITE, mapped,
                                                           D3D11_MAP_FLAG_DO_NOT_WAIT) >= 0)
                return texture;
        }
    }

    D3D11_TEXTURE2D_DESC stagingDesc = desc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Texture2D* texture = nullptr;
    if (m_d3dDevice->CreateTexture2D(&stagingDesc, nullptr, &texture) < 0)
        return nullptr;
    if (Map<ID3D11Texture2D, D3D11_TEXTURE2D_DESC>(texture, 0, D3D11_MAP_WRITE, mapped) < 0) {
        texture->Release();
        return nullptr;
    }
    const ReUsePair pair(texture, D3D11FrameCounter + 1000);
    PushBack(&m_stagingTextures, pair);
    return texture;
}

// 18018C2C0
CTexture* CRenderDeviceD3D11::CreateTexture(const void* data, uint32 size, const void* header,
                                            ColorSpace::Enum colorSpace, uint32 skipMips) {
    DirectX::ScratchImage unused;
    DirectX::TexMetadata metadata;
    if (DirectX::GetMetadataFromDDSMemory(data, size, 0, metadata) < 0)
        return nullptr;

    if (!(metadata.miscFlags & DirectX::TEX_MISC_TEXTURECUBE) && metadata.dimension != DirectX::TEX_DIMENSION_TEXTURE3D) {
        // Into a used texture of the same shape, if there is one
        DirectX::ScratchImage images;
        if (DirectX::LoadFromDDSMemory(data, size, 0, &metadata, images) < 0)
            return nullptr;
        metadata.format = DirectX::MakeTypeless(metadata.format);
        images.OverrideFormat(metadata.format);

        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = metadata.width;
        desc.Height = metadata.height;
        desc.MipLevels = metadata.mipLevels;
        desc.ArraySize = metadata.arraySize;
        desc.Format = metadata.format;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        uint32 skipped = desc.MipLevels - 1;
        if (static_cast<int>(skipMips) < static_cast<int>(skipped))
            skipped = skipMips;
        D3D11_TEXTURE2D_DESC textureDesc = desc;
        if (skipped) {
            textureDesc.Width = desc.Width >> skipped > 1 ? desc.Width >> skipped : 1;
            textureDesc.Height = desc.Height >> skipped > 1 ? desc.Height >> skipped : 1;
            textureDesc.MipLevels = desc.MipLevels - skipped;
        }
        if (CTexture* texture = FindReusableTexture(textureDesc)) {
            if (texture->m_nativeResource) {
                D3D11_TEXTURE2D_DESC stagingDesc = desc;
                stagingDesc.MipLevels = 1;
                for (uint32 i = 0; i < metadata.mipLevels; ++i) {
                    if (i >= skipped) {
                        const DirectX::Image* image = images.GetImage(i, 0, 0);
                        D3D11_MAPPED_SUBRESOURCE mapped;
                        ID3D11Texture2D* staging = nullptr;
                        if (image->width >= 4 && image->height >= 4)
                            staging = FindStagingTexture(mapped, stagingDesc);
                        if (staging) {
                            CopyRows(mapped, *image);
                            Unmap(staging, 0);
                            GetInstance()->_GetD3D11DeviceContext()->CopySubresourceRegion(
                                texture->m_nativeResource, i - skipped, 0, 0, 0, staging, 0, nullptr);
                        } else {
                            GetInstance()->_GetD3D11DeviceContext()->UpdateSubresource(
                                texture->m_nativeResource, i - skipped, nullptr, image->pixels, image->rowPitch,
                                image->slicePitch);
                        }
                    }
                    stagingDesc.Width = stagingDesc.Width >> 1 ? stagingDesc.Width >> 1 : 1;
                    stagingDesc.Height = stagingDesc.Height >> 1 ? stagingDesc.Height >> 1 : 1;
                }
                return texture;
            }
            delete texture;
        }
    }

    CRenderStats::Increment(CRenderStats::GetInstance()->m_textureCreateCount);
    CTexture* texture = new CTexture;
    texture->Initialize(data, size, header, colorSpace, skipMips);
    if (!texture->m_nativeResource) {
        delete texture;
        return nullptr;
    }
    return texture;
}

// 18018C870
CRenderDeviceD3D11::CSwapChain& CRenderDeviceD3D11::CSwapChain::operator=(const CSwapChain& other) {
    m_refcount = other.m_refcount;
    m_swapChain = other.m_swapChain;
    m_texture = other.m_texture;
    m_surface = other.m_surface;
    m_window = other.m_window;
    m_output = other.m_output;
    return *this;
}

// Takes the swap chain's output and first buffer. False when it has no buffer (our name: twice inlined).
__forceinline bool CRenderDeviceD3D11::CSwapChain::Update() {
    m_swapChain->GetContainingOutput(m_output.GetForInit());
    com_ptr<ID3D11Texture2D> backBuffer;
    if (m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.GetForInit())) < 0)
        return false;
    CTexture* texture = new CTexture;
    texture->Initialize(backBuffer);
    {
        CSmartPtr<CSurface> surface = CreateSurfaceFromTexture(texture, 0);
        m_texture = texture;
        m_surface = surface;
    }
    texture->Release();
    return true;
}

// 18018C950
CSmartPtr<CSurface> CRenderDeviceD3D11::GetSwapChainSurface(unsigned int handle) {
    CSwapChain& swapChain = m_swapChains[handle];
    if (!swapChain.m_swapChain) {
        uint32 width = m_videoMode.iWidth, height = m_videoMode.iHeight;
        if (m_useWindowSize) {
            RECT rect;
            GetClientRect(static_cast<HWND>(swapChain.m_window), &rect);
            width = rect.right - rect.left;
            height = rect.bottom - rect.top;
        }
        DXGI_SWAP_CHAIN_DESC desc = m_swapChainDesc;
        desc.BufferDesc.Width = width;
        desc.BufferDesc.Height = height;
        desc.OutputWindow = static_cast<HWND>(swapChain.m_window);
        if (m_dxgiFactory->CreateSwapChain(m_d3dDevice, &desc, swapChain.m_swapChain.GetForInit()) < 0)
            return CSmartPtr<CSurface>();
        if (!swapChain.Update())
            return CSmartPtr<CSurface>();
    }
    return swapChain.m_surface;
}

// 18018CB70  A new size or refresh rate takes a new swap chain, made while the old one still has the window.
void CRenderDeviceD3D11::ResizeSwapChainSurfaces() {
    for (unsigned int i = 0; i < m_swapChains.Size(); ++i) {
        CSwapChain& swapChain = m_swapChains[i];
        if (!swapChain.m_refcount || !swapChain.m_window)
            continue;
        const HWND window = static_cast<HWND>(swapChain.m_window);
        uint32 width = m_videoMode.iWidth, height = m_videoMode.iHeight;
        if (m_useWindowSize) {
            RECT rect;
            if (!GetClientRect(window, &rect))
                continue;
            width = rect.right - rect.left;
            height = rect.bottom - rect.top;
        }
        if (!swapChain.m_swapChain)
            continue;
        DXGI_SWAP_CHAIN_DESC desc;
        swapChain.m_swapChain->GetDesc(&desc);
        if (desc.BufferDesc.Width == width && desc.BufferDesc.Height == height &&
            desc.BufferDesc.RefreshRate.Numerator == CRenderConfig::GetInstance()->m_refreshRate)
            continue;

        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->ClearState();
        desc.BufferDesc.Width = width;
        desc.BufferDesc.Height = height;
        desc.BufferDesc.RefreshRate.Denominator = 1;
        desc.BufferDesc.RefreshRate.Numerator = CRenderConfig::GetInstance()->m_refreshRate;
        int fullscreen = 0;
        swapChain.m_swapChain->GetFullscreenState(&fullscreen, nullptr);
        if (fullscreen)
            swapChain.m_swapChain->SetFullscreenState(0, nullptr);
        CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->OMSetRenderTargets(0, nullptr, nullptr);
        com_ptr<IDXGISwapChain> newSwapChain;
        m_dxgiFactory->CreateSwapChain(m_d3dDevice, &desc, newSwapChain.GetForInit());
        swapChain.m_swapChain = newSwapChain;  // null when that failed, and used all the same
        if (fullscreen) {
            ShowWindow(static_cast<HWND>(swapChain.m_window), SW_MINIMIZE);
            ShowWindow(static_cast<HWND>(swapChain.m_window), SW_RESTORE);
            swapChain.m_swapChain->SetFullscreenState(1, nullptr);
        }
        swapChain.Update();
    }
}

// The frame the capture saves is named after this, once: the original's function-local static, its guard and destructor.
extern __declspec(dllimport) ndString s_backBufferNameID __asm__(
    "?backBufferNameID@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4V?$ndStringBase@D@@A");
extern __declspec(dllimport) unsigned int s_backBufferNameIDGuard __asm__(
    "?$S3@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4IA");
void DestroyBackBufferNameID() __asm__(
    "??__FbackBufferNameID@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@2@@Z@YAXXZ");
extern __declspec(dllimport) float s_frameCounter __asm__(
    "?framecounter@?4??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4MA");

// 18018F100
void CRenderDeviceD3D11::Flip(const SFlipParams& params) {
    _SetRenderTarget(0, CSmartPtr<CSurface>());
    _SetDepthStencil(CSmartPtr<CSurface>());
    if (oaIsRunning())  // Open Automate, benchmarks
        oaDisplayFrame(s_frameCounter += 1.0f);

    CSwapChain& swapChain = m_swapChains[params.m_swapChainHandle];
    SetDeviceAccess(RTBlock::Render, RTBlock::Flip);
    HRESULT result = 0;
    if (swapChain.m_swapChain)
        result = swapChain.m_swapChain->Present(params.m_vSyncInterval, 0);
    {
        IDeviceObject& device = GetDeviceObject();
        GetStateCache()->CommitDefaultState(device);
    }
    const EReadyLevel level = GetReadyLevelFromResult(result);
    if (level != m_readyLevel) {
        if (level == EReadyLevel_LostDeviceAndReset)
            m_d3dDevice->GetDeviceRemovedReason();
        m_readyLevel = level;
    }
    if (level == EReadyLevel_Ready) {
        ++D3D11FrameCounter;
        for (int i = 0; m_reusableTextures.m_size; ++i) {
            CReusableTexture& reusable = *static_cast<CReusableTexture*>(m_reusableTextures.Front());
            if (reusable.m_expiryFrame >= D3D11FrameCounter || i >= 2)
                break;
            reusable.m_texture->m_isReusable = false;
            reusable.m_texture->Release();
            m_reusableTextures.PopFront();
        }
        for (int i = 0; m_stagingTextures.m_size; ++i) {
            ReUsePair& staging = *static_cast<ReUsePair*>(m_stagingTextures.Front());
            if (staging.m_expiryFrame >= D3D11FrameCounter || i >= 1)
                break;
            staging.m_texture->Release();
            m_stagingTextures.PopFront();
        }
    }
    m_constantBufferPool->ResetPool();
    ResizeSwapChainSurfaces();
    UpdateIsInFullscreen();
    UpdateIsBorderless();
    SetDeviceAccess(RTBlock::Flip, RTBlock::Render);

    if (CFrameRecorder::GetInstance()->IsCapturing()) {
        if (!(s_backBufferNameIDGuard & 1)) {
            s_backBufferNameIDGuard |= 1;
            s_backBufferNameID = "Color";
            atexit(DestroyBackBufferNameID);
        }
        CSmartPtr<CSurface> backBuffer = GetSwapChainSurface(params.m_swapChainHandle);
        CFrameRecorder::GetInstance()->CopyBuffer(backBuffer, s_backBufferNameID, false,
                                                  CFrameRecorderBase::ECaptureMode(0));
    }
    if (gfx_D3D11DumpLiveObjects == 1)
        gfx_D3D11DumpLiveObjects = 0;
}

// 18018F600
void CRenderDeviceD3D11::ReleaseSwapChain(unsigned int handle) {
    CSwapChain& swapChain = m_swapChains[handle];
    if (--swapChain.m_refcount == 0)
        swapChain = CSwapChain();
}

// 180192220
unsigned int CRenderDeviceD3D11::GetSwapChain(void* window) {
    if (!window) {
        if (m_useWindowSize)
            return ~0u;
        window = m_viewWindow;
    }
    unsigned int index = ~0u, i = 0;
    for (CSwapChain* swapChain = m_swapChains.Begin(); swapChain != m_swapChains.End(); ++swapChain, ++i) {
        if (swapChain->m_refcount && swapChain->m_window == window) {
            index = i;
            break;
        }
    }
    if (index == ~0u) {
        i = 0;
        for (CSwapChain* swapChain = m_swapChains.Begin(); swapChain != m_swapChains.End(); ++swapChain, ++i) {
            if (!swapChain->m_refcount) {
                index = i;
                break;
            }
        }
    }
    if (index == ~0u) {
        index = m_swapChains.Size();
        new (m_swapChains.Append(1)) CSwapChain;
    }
    CSwapChain& swapChain = m_swapChains[index];
    if (!swapChain.m_refcount)
        swapChain.m_window = window;
    ++swapChain.m_refcount;
    return index;
}

// 180AE0E90
int CRenderDeviceD3D11::SetGammaRamp(float, float, float) { return 1; }

// 180B810F0
void CRenderDeviceD3D11::_EndFrame() { m_hasBegunFrame = false; }

// 1814F19E0, all three
void CRenderDeviceD3D11::SetWireframeMode(bool) {}
void CRenderDeviceD3D11::Suspend() {}
void CRenderDeviceD3D11::Resume() {}

// 1816C94C0, all of them
bool CRenderDeviceD3D11::IsAlphaToCoverageSupported() { return true; }
bool CRenderDeviceD3D11::IsHardwareShadowMapCompareSupported() { return true; }
bool CRenderDeviceD3D11::IsDepthTextureSupported() { return true; }
bool CRenderDeviceD3D11::IsDepthTexture24Bits() { return true; }
bool CRenderDeviceD3D11::IsVertexTextureFetchSupported() { return true; }
bool CRenderDeviceD3D11::IsFloatingPointFilteringSupported() { return true; }
bool CRenderDeviceD3D11::IsTextureArraySupported() { return true; }
bool CRenderDeviceD3D11::Is10BitsARGBRTSurfaceSupported() { return true; }
bool CRenderDeviceD3D11::Is10BitsARGBRTTextureSupported() { return true; }
bool CRenderDeviceD3D11::IsWrapSupportedOnNonPow2() { return true; }
bool CRenderDeviceD3D11::IsRenderTargetValid(SurfaceFormat::Enum) { return true; }
bool CRenderDeviceD3D11::IsHDRMSAA2XSupported() const { return true; }
bool CRenderDeviceD3D11::IsHDRMSAA4XSupported() const { return true; }

// 181FD0180, both
bool CRenderDeviceD3D11::IsFetch4Supported() { return false; }
bool CRenderDeviceD3D11::MustCorrectTexelToPixelMapping() { return false; }

// 1806FB930
SStateCache* CRenderDeviceD3D11::GetStateCache() { return m_stateCache; }
}  // namespace Device3D
