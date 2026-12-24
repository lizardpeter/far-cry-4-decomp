// The device's swap chains over enhanced/present: docs/presentation.md.
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/framerecorder.h"
#include "present/com.h"
#include "present/present.h"
#include "present/reflex.h"
#include "runtime/enhanced.h"

FC4_CRT void exit(int code);
FC4_CRT int MessageBoxA(HWND window, const char* text, const char* caption, unsigned int type);
FC4_ORIGINAL(void, OriginalInitialize,
             "?Initialize@CRenderDeviceD3D11@Device3D@@UEAAXKKAEBVCPlatformContext@@KW4Enum@MultiSampleType@2@I@Z",
             Device3D::CRenderDeviceD3D11* self, uint32 width, uint32 height, const CPlatformContext& context,
             uint32 refreshRate, Device3D::MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality);
FC4_ORIGINAL(void, OriginalRelease, "?Release@CRenderDeviceD3D11@Device3D@@UEAAXXZ", Device3D::CRenderDeviceD3D11* self);
FC4_ORIGINAL(void, OriginalReleaseSwapChain, "?ReleaseSwapChain@CRenderDeviceD3D11@Device3D@@UEAAXI@Z",
             Device3D::CRenderDeviceD3D11* self, unsigned int handle);

class CConstantBufferPool {
public:
    void ResetPool();
};
extern "C" int oaIsRunning();
extern "C" void oaDisplayFrame(double frame);
extern "C" int atexit(void (*function)());
FC4_EXTERN_STATIC(int, gfx_D3D11DumpLiveObjects);
FC4_EXTERN uint32 D3D11FrameCounter;

// P0040 (B0127). 18240ED7C, the game's one way to DXGI: a factory of the newest version instead of 1.0.
extern "C" HRESULT CreateDXGIFactory(const GUID& iid, void** factory) { return PresentCreateFactory(iid, factory); }

namespace Device3D {
static const uint32 wmToggledFullscreen = 0x793;  // to the game's window procedure; wParam: whether it is full screen now

static void ApplyMode(CRenderDeviceD3D11& device) {
    PresentMode mode;
    mode.exclusive = device.m_isInFullscreen;
    mode.borderless = CRenderConfig::GetInstance()->m_borderless != 0;
    mode.canChangeStyle = device.m_canChangeWindowStyle && !device.m_useWindowSize;
    mode.width = device.m_videoMode.iWidth;
    mode.height = device.m_videoMode.iHeight;
    PresentSetMode(mode);
}

static void ChangeFullscreen(CRenderDeviceD3D11& device, bool fullscreen) {
    if (device.m_isInFullscreen != fullscreen) {
        device.m_isInFullscreen = fullscreen;
        if (device.m_mainWindow)
            PostMessageA(device.m_mainWindow, wmToggledFullscreen, fullscreen, 0);
    }
    ApplyMode(device);
}

static void ToggleFullscreen() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    if (!device || device->m_useWindowSize)
        return;
    const bool fullscreen = !device->m_isInFullscreen;
    CRenderConfig::GetInstance()->m_startFullscreen = fullscreen;
    ChangeFullscreen(*device, fullscreen);
}

static EReadyLevel GetReadyLevelFromResult(HRESULT result) {
    if (result == HRESULT(DXGI_STATUS_OCCLUDED))
        return EReadyLevel_NotReady;
    // Direct3D 11 has no device that can be reset: each of these means a new device and new resources.
    if (result == HRESULT(DXGI_ERROR_DEVICE_REMOVED) || result == HRESULT(DXGI_ERROR_DEVICE_RESET) ||
        result == kDeviceHung || result == kDriverInternalError)
        return EReadyLevel_LostDeviceAndReset;
    return EReadyLevel_Ready;  // a change of mode, or a call it didn't like: the next frame resizes the buffers
}

// Takes the swap chain's output and first buffer, as the original's inlined function of this name.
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

static bool MakeSwapChain(CRenderDeviceD3D11& device, CRenderDeviceD3D11::CSwapChain& swapChain, bool main, uint32 width,
                          uint32 height) {
    DXGI_SWAP_CHAIN_DESC desc = device.m_swapChainDesc;
    desc.BufferDesc.Width = width;
    desc.BufferDesc.Height = height;
    desc.OutputWindow = static_cast<HWND>(swapChain.m_window);
    if (PresentCreateSwapChain(device.m_dxgiFactory, device.m_d3dDevice, desc, main, swapChain.m_swapChain.GetForInit()) < 0)
        return false;
    if (main && !device.m_useWindowSize) {
        PresentAttachWindow(desc.OutputWindow, ToggleFullscreen);
        ApplyMode(device);
    }
    return swapChain.Update();
}

// Everything of ours that refers to the buffers. DXGI neither resizes nor lets go of a window while anything does.
static void DropBuffers(CRenderDeviceD3D11::CSwapChain& swapChain) {
    swapChain.m_surface = CSmartPtr<CSurface>();
    swapChain.m_texture = static_cast<CTexture*>(nullptr);
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->ClearState();
}

// P0040 (B0128). 18018C950
// Flip model, waitable, tearing, or the best the system has. Always made windowed.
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
        if (!MakeSwapChain(*this, swapChain, handle == 0, width, height))
            return CSmartPtr<CSurface>();
    }
    return swapChain.m_surface;
}

// P0041 (B0129, B0130). 18018CB70, by the render thread after each present
// Resizes the buffers of the swap chain it has. Only exclusive full screen takes a new one, made after the old one is gone.
void CRenderDeviceD3D11::ResizeSwapChainSurfaces() {
    for (unsigned int i = 0; i < m_swapChains.Size(); ++i) {
        CSwapChain& swapChain = m_swapChains[i];
        if (!swapChain.m_refcount || !swapChain.m_window || !swapChain.m_swapChain)
            continue;
        uint32 width = m_videoMode.iWidth, height = m_videoMode.iHeight;
        if (m_useWindowSize) {
            RECT rect;
            if (!GetClientRect(static_cast<HWND>(swapChain.m_window), &rect))
                continue;
            width = rect.right - rect.left;
            height = rect.bottom - rect.top;
        }
        if (!width || !height)  // minimized
            continue;
        if (i == 0 && PresentBeginReplace()) {
            DropBuffers(swapChain);
            swapChain.m_swapChain.Release();
            CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->Flush();  // Direct3D destroys objects late
            MakeSwapChain(*this, swapChain, true, width, height);  // if that fails, GetSwapChainSurface tries again
            PresentEndReplace();
            PresentWindowApply();
            continue;
        }
        DXGI_SWAP_CHAIN_DESC desc;
        swapChain.m_swapChain->GetDesc(&desc);
        const bool isStale = i == 0 && PresentTakeStale();
        if (desc.BufferDesc.Width == width && desc.BufferDesc.Height == height && !isStale)
            continue;
        DropBuffers(swapChain);
        const HRESULT result =
            swapChain.m_swapChain->ResizeBuffers(desc.BufferCount, width, height, DXGI_FORMAT_UNKNOWN, desc.Flags);
        if (result < 0) {
            static bool logged;
            if (!logged)
                EnhancedLog("the swap chain's buffers could not be resized:", unsigned(result));
            logged = true;
            if (i == 0)
                PresentMarkStale();
        }
        swapChain.Update();
    }
}

// P0041. 18017CE20, by the window's thread
// The render thread sees the new size itself, after its next present. Here it may be in the middle of a frame.
void CRenderDeviceD3D11::OnResizeSwapChainSurfaces() {}

// P0042 (B0132). 180184A30, by both threads
// Whether the mode is full screen. The original asked DXGI, and took a player who switched to another window for one who
// chose a window.
void CRenderDeviceD3D11::UpdateIsInFullscreen() {
    if (m_useWindowSize)
        m_isInFullscreen = false;
}

static void ReportLostDevice(ID3D11Device* device) {
    PresentLeaveExclusive();
    EnhancedLog("the graphics device is gone. GetDeviceRemovedReason:", unsigned(device->GetDeviceRemovedReason()));
    MessageBoxA(nullptr, "The graphics driver stopped or was updated, and the game can't go on. The reason is in fc4_enhanced.log.",
                "Far Cry 4", 0x10010 /* error, in front */);
    exit(-1);
}

// P0042 (B0131, B0146). 180184880, by the engine thread while the render thread is idle, when a display setting changed
bool CRenderDeviceD3D11::ResetDevice() {
    if (m_readyLevel == EReadyLevel_LostDeviceAndReset)
        ReportLostDevice(m_d3dDevice);
    m_videoMode.iWidth = m_swapChainDesc.BufferDesc.Width = CRenderConfig::GetInstance()->GetResolutionX();
    m_videoMode.iHeight = m_swapChainDesc.BufferDesc.Height = CRenderConfig::GetInstance()->GetResolutionY();
    ChangeFullscreen(*this, CRenderConfig::GetInstance()->m_startFullscreen != 0 && !m_useWindowSize);
    return true;
}

// P0043. 180180880
EReadyLevel CRenderDeviceD3D11::GetReadyLevel() {
    if (m_readyLevel == EReadyLevel_NotReady || m_readyLevel == EReadyLevel_Reset) {
        EReadyLevel level = EReadyLevel_Ready;
        for (CSwapChain* swapChain = m_swapChains.Begin(); swapChain != m_swapChains.End() && level == EReadyLevel_Ready;
             ++swapChain) {
            if (swapChain->m_swapChain)
                level = GetReadyLevelFromResult(swapChain->m_swapChain->Present(0, DXGI_PRESENT_TEST));
        }
        m_readyLevel = level;
    }
    return m_readyLevel;
}

extern __declspec(dllimport) ndString s_backBufferNameID __asm__(
    "?backBufferNameID@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4V?$ndStringBase@D@@A");
extern __declspec(dllimport) unsigned int s_backBufferNameIDGuard __asm__(
    "?$S3@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4IA");
void DestroyBackBufferNameID() __asm__(
    "??__FbackBufferNameID@?CA@??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@2@@Z@YAXXZ");
extern __declspec(dllimport) float s_frameCounter __asm__(
    "?framecounter@?4??Flip@CRenderDeviceD3D11@Device3D@@UEAAXAEBUSFlipParams@3@@Z@4MA");

// P0043 (B0128, B0132). 18018F100
// The original's work with another present: the interval is the enhanced build's setting, without vsync a window tears,
// Reflex is told, and the window is left to its own thread.
void CRenderDeviceD3D11::Flip(const SFlipParams& params) {
    const bool isMain = params.m_swapChainHandle == 0;
    _SetRenderTarget(0, CSmartPtr<CSurface>());
    _SetDepthStencil(CSmartPtr<CSurface>());
    if (oaIsRunning())
        oaDisplayFrame(s_frameCounter += 1.0f);

    CSwapChain& swapChain = m_swapChains[params.m_swapChainHandle];
    SetDeviceAccess(RTBlock::Render, RTBlock::Flip);
    HRESULT result = 0;
    if (swapChain.m_swapChain) {
        if (isMain) {
            EnhancedReflexMarker(kReflexRenderSubmitEnd);
            EnhancedReflexMarker(kReflexPresentStart);
        }
        result = PresentFrame(swapChain.m_swapChain, isMain);
        if (isMain)
            EnhancedReflexMarker(kReflexPresentEnd);
    }
    {
        IDeviceObject& device = GetDeviceObject();
        GetStateCache()->CommitDefaultState(device);
    }
    m_readyLevel = GetReadyLevelFromResult(result);
    if (m_readyLevel == EReadyLevel_Ready) {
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

// P0040 (B0127). 1801897C0
void CRenderDeviceD3D11::Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                                    MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) {
    OriginalInitialize(this, width, height, context, refreshRate, multiSampleType, multiSampleQuality);
    // Alt+Enter and the switch to another window are handled in enhanced/present/window.cpp.
    m_dxgiFactory->MakeWindowAssociation(m_mainWindow,
                                         DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_PRINT_SCREEN);
    PresentDeviceCreated(m_d3dDevice, g_d3dImmediateContext);
    EnhancedReflexInitialize(m_d3dDevice);
}

// P0042. 18018F600 and 18018CEB0: DXGI doesn't allow the end of a swap chain that is in full screen.
void CRenderDeviceD3D11::ReleaseSwapChain(unsigned int handle) {
    if (m_swapChains[handle].m_refcount == 1)
        PresentReleased(m_swapChains[handle].m_swapChain);
    OriginalReleaseSwapChain(this, handle);
}
void CRenderDeviceD3D11::Release() {
    for (unsigned int i = 0; i < m_swapChains.Size(); ++i)
        PresentReleased(m_swapChains[i].m_swapChain);
    OriginalRelease(this);
}
}  // namespace Device3D
