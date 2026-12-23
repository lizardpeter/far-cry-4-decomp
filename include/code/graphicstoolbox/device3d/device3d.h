// The abstract device: what the renderer asks of a graphics API goes through CRenderDevice's vtable. The PC build has one
// implementation, CRenderDeviceD3D11 (code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h), which adds
// five virtuals of its own that the renderer needs too: the state cache, the viewport offset and the compute passes.
// docs/device3d.md describes the contract.
//
// Functions with a leading underscore are called through IDeviceObject. Slot numbers are byte offsets into the vtable.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/math/vector.h"
#include "code/graphicstoolbox/device3d/surface.h"
#include "code/graphicstoolbox/device3d/texture.h"
#include "external/d3d11/d3d11.h"

class CConstantBufferPool;
class CPlatformContext;
class CRenderStates;
class IShaderParameterProvider;
template <class R> class CSimpleCallback0;
using ndVec4f = ndVec_tpl<float, 4>;
template <class F> struct Matrix44_tpl;

class CRenderStatesDynamicValues {
public:
    uint32 m_stencilRef;
    uint32 m_blendFactor;  // 0xAARRGGBB
    uint32 m_alphaRef;
};

namespace Device3D {
class CStructuredBufferTypeless;
struct SD3D11StateCache;
struct SStateCache;

struct SFlipParams {
    uint32 m_swapChainHandle;  // from GetSwapChain
    uint32 m_vSyncInterval;
    uint32 m_vSyncTearWindow;  // not used on PC
};

struct SVideoMode {
    struct Viewport {
        uint32 left, top, right, bottom;
    };
    bool bIsProgressiveDisplay;
    bool bIsWideScreen;
    bool bIsHighDefinition;
    bool isMultiMonitor;
    bool bIsSuperSamplingActivated;
    uint32 iWidth;
    uint32 iHeight;
    float fAspectRatio;
    bool unk_14;
    ndVector<Viewport> viewports;
};
FC4_OFFSET(SVideoMode, iWidth, 0x8);
FC4_OFFSET(SVideoMode, viewports, 0x18);
FC4_SIZE(SVideoMode, 0x28);

class CRenderDevice {
public:
    // +000
    virtual CTexture* CreateTexture(const void* data, uint32 size, const void* header, ColorSpace::Enum colorSpace,
                                    uint32 skipMips) = 0;
    // The way out to Direct3D: null from any other back end.
    virtual ID3D11Device* GetD3D11Device();                         // +008
    virtual ID3D11DeviceContext* _GetD3D11DeviceContext();          // +010
    virtual ID3D11DeviceContext* GetD3D11ImmediateDeviceContext();  // +018
    virtual SD3D11StateCache* _GetD3D11StateCache();                // +020
    // Do nothing on PC. +028 to +040
    virtual void AddOnLostDeviceCallback(const CSimpleCallback0<void>& callback);
    virtual void RemoveOnLostDeviceCallback(const CSimpleCallback0<void>& callback);
    virtual void AddOnResetDeviceCallback(const CSimpleCallback0<void>& callback);
    virtual void RemoveOnResetDeviceCallback(const CSimpleCallback0<void>& callback);
    // +048
    virtual void _SetViewport(uint32 x, uint32 y, uint32 width, uint32 height) = 0;
    virtual void _GetViewport(uint32& x, uint32& y, uint32& width, uint32& height) = 0;
    virtual void _SetDepthClipPlanes(float minZ, float maxZ) = 0;
    virtual void _GetDepthClipPlanes(float& minZ, float& maxZ) = 0;
    // Recorded, and done by the next _BeginFrame. `flags` are ClearMode's. +068
    virtual void _Clear(const uint32 flags, const ndVec4f& color, float depth, uint32 stencil) = 0;
    // A pass: binds the render targets and viewport set before it, and clears. +070
    virtual void _BeginFrame() = 0;
    virtual void _EndFrame() = 0;
    virtual void _UnbindShaderResources() = 0;             // +080, puts the whole context back to its defaults
    virtual void Flip(const SFlipParams& params) = 0;      // +088
    virtual unsigned int GetSwapChain(void* window) = 0;   // +090, a counted handle; ~0 for none
    virtual void ReleaseSwapChain(unsigned int handle) = 0;
    virtual void OnResizeSwapChainSurfaces() = 0;          // +0A0
    virtual CSmartPtr<CSurface> GetSwapChainSurface(unsigned int handle) = 0;
    virtual bool HasFlipBeenCalledOnce();                  // +0B0
    virtual EReadyLevel GetReadyLevel() = 0;
    virtual void OnLostDevice();                           // +0C0
    virtual bool ResetDevice();
    virtual void OnResetDevice();                          // +0D0
    virtual bool IsInitialized() const;
    virtual void ReInitialize(uint32 width, uint32 height, uint32 refreshRate, const CPlatformContext& context,
                              MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) = 0;  // +0E0
    virtual void Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                            MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) = 0;
    virtual void InitializeThread() = 0;                   // +0F0
    virtual void Release() = 0;
    virtual int SetGammaRamp(float gamma, float brightness, float contrast) = 0;  // +100, does nothing on PC
    virtual void _SetScissorTestEnabled(bool enabled) = 0;
    virtual bool _GetScissorTestEnabled() = 0;             // +110
    virtual void _SetScissorRect(int left, int top, int right, int bottom) = 0;
    virtual void _GetScissorRect(int& left, int& top, int& right, int& bottom) = 0;  // +120
    virtual void _SetUserClipPlaneEnabled(bool enabled) = 0;
    virtual bool _GetUserClipPlaneEnabled() const = 0;     // +130
    virtual void _SetUserClipPlane(const ndVec4f& plane) = 0;
    virtual ndVec4f _GetUserClipPlane() const = 0;         // +140
    virtual IShaderParameterProvider* _GetUserClipPlaneProvider();
    virtual void SetWireframeMode(bool wireframe) = 0;     // +150, does nothing
    virtual void GetScreenToTexCoordMapping(Matrix44_tpl<float>& mapping, float width, float height) = 0;
    virtual bool MustCorrectTexelToPixelMapping() = 0;     // +160
    virtual void _SetStreamSourceFreq(uint32 stream, uint32 divider, bool instanceData);
    virtual void _ResetStreamSource(uint32 stream) = 0;    // +170
    virtual void _ResetStreamSourceFreq(uint32 stream);
    virtual void _ResetSamplerTextures();                  // +180
    virtual void _SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) = 0;
    virtual void _SetDepthStencil(CSmartPtr<CSurface> surface) = 0;  // +190
    virtual CSmartPtr<CSurface> _GetRenderTarget(uint32 index) = 0;
    virtual CSmartPtr<CSurface> _GetDepthStencil() = 0;    // +1A0
    // Overloads take vtable slots in reverse order of declaration: +1A8 is the CTexture one.
    virtual void _ResolveColor(CSmartPtr<CSurface> surface, uint32 renderTarget, bool clear) = 0;  // +1B0
    virtual void _ResolveColor(CTexture* texture, uint32 renderTarget, bool clear) = 0;            // +1A8
    virtual void ResolveDepth(CSmartPtr<CSurface> dest) = 0;                                       // +1C8
    virtual void ResolveDepth(CTexture* dest) = 0;                                                 // +1C0
    virtual void ResolveDepth(CSmartPtr<CSurface> source, CTexture* dest) = 0;                     // +1B8, does nothing
    virtual void CopyResource(CTexture* dest, CTexture* source) = 0;                               // +1D0
    virtual void CopySubResource(CTexture* dest, unsigned int destMip, unsigned int destSlice, unsigned int destX,
                                 unsigned int destY, unsigned int destZ, CTexture* source, unsigned int sourceMip,
                                 unsigned int sourceSlice) = 0;                                    // +1E0
    virtual void CopySubResource(CStructuredBufferTypeless* dest, unsigned int destOffset,
                                 CStructuredBufferTypeless* source) = 0;                           // +1D8
    virtual void Copy(CStructuredBufferTypeless* dest, CStructuredBufferTypeless* source) = 0;     // +1E8
    virtual void UpdateSubResource(CStructuredBufferTypeless* dest, unsigned int offset, const void* data,
                                   unsigned int size) = 0;                                         // +1F0
    // `id` is the states' hash, the key of the native state objects made from them. +1F8
    virtual void _ApplyRenderStates(uint64 id, const CRenderStates& states, uint32 unused) = 0;
    virtual void _ApplyRenderStatesDynamicOnly(uint64 id, const CRenderStates& states,
                                               const CRenderStatesDynamicValues& values) = 0;
    // +208
    virtual void _DrawPrimitive(const PrimitiveType::Enum type, uint32 startVertex, uint32 primitiveCount) = 0;
    virtual void _DrawIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32 minVertex,
                                       uint32 vertexCount, uint32 startIndex, uint32 primitiveCount) = 0;
    virtual void _DrawInstancedIndexedPrimitive(const PrimitiveType::Enum type, uint32 baseVertex, uint32 minVertex,
                                                uint32 vertexCount, uint32 startIndex, uint32 primitiveCount,
                                                uint32 instanceCount) = 0;
    virtual void _DrawInstancedPrimitive(const PrimitiveType::Enum type, uint32 primitiveCount, uint32 instanceCount,
                                         uint32 startVertex) = 0;
    virtual bool CanDrawQuadPrimitives();                  // +228
    virtual void _Dispatch(uint32 x, uint32 y, uint32 z) = 0;
    virtual void Suspend() = 0;                            // +238
    virtual void Resume() = 0;
    virtual bool IsDepthBufferInverted();                  // +248, true: 1 is near
    virtual bool IsShaderModelSupported(uint32 major, uint32 minor) = 0;
    virtual bool IsUAVSupported() = 0;
    virtual bool IsAlphaToCoverageSupported() = 0;         // +260, true as all those after it unless noted
    virtual bool IsHardwareShadowMapCompareSupported() = 0;
    virtual bool IsDepthTextureSupported() = 0;            // +270
    virtual bool IsFetch4Supported() = 0;                  // false
    virtual bool IsDepthTexture24Bits() = 0;               // +280
    virtual bool IsVertexTextureFetchSupported() = 0;
    virtual bool IsFloatingPointFilteringSupported() = 0;  // +290
    virtual bool IsTextureArraySupported() = 0;
    virtual bool Is10BitsARGBRTSurfaceSupported() = 0;     // +2A0
    virtual bool Is10BitsARGBRTTextureSupported() = 0;
    virtual bool IsWrapSupportedOnNonPow2() = 0;           // +2B0
    // This one and the two at +300 return true, are one function in the original and are never called: which of the
    // three slots is whose is a guess.
    virtual bool IsRenderTargetValid(SurfaceFormat::Enum format) = 0;
    virtual bool IsMultithreadingSupported() = 0;          // +2C0, command lists by the driver
    virtual bool IsConcurrentCreatesSupported() = 0;       // creation of resources from any thread by the driver
    virtual bool IsBC6BC7TextureSupported() = 0;           // +2D0
    virtual bool IsVirtualTextureSupported() = 0;
    virtual uint32 GetNumberOfGPU();                       // +2E0
    virtual unsigned int GetNumberOfSamples() const = 0;   // of the last surface bound
    virtual bool IsInFullscreen() = 0;                     // +2F0, asks the swap chain and follows it
    virtual bool LazyIsInFullscreen() = 0;                 // as of the last frame
    virtual bool IsHDRMSAA2XSupported() const = 0;         // +300
    virtual bool IsHDRMSAA4XSupported() const = 0;
    virtual void FlushAndWaitComputeShaders();             // +310, does nothing; the last

    // Hands the device from one user to the next, spinning until the one it expects has let go.
    static void SetDeviceAccess(RTBlock::Enum from, RTBlock::Enum to);
    static void SetDeviceAccessFallback(RTBlock::Enum from, RTBlock::Enum to, uint32 timeout, RTBlock::Enum fallbackFrom,
                                        RTBlock::Enum fallbackTo);
    void AcquireThreadOwnership();
    void ReleaseThreadOwnership();
    const SVideoMode& GetVideoMode() const;
    void _SetRenderTarget(uint32 index, CTexture* texture);
    void _SetDepthStencil(CTexture* texture);

    __forceinline static CRenderDevice* GetInstance() { return ms_instance; }

protected:
    CRenderDevice();
    ~CRenderDevice();  // not virtual; inlined in the derived one
    void DetectSLI(IUnknown* device);
    void DetectMultiMonitorAndWidescreen(const CPlatformContext& context);

    FC4_EXTERN_MEMBER CRenderDevice* ms_instance;
    FC4_EXTERN_MEMBER volatile long ms_blockDeviceAccessCS;  // an RTBlock::Enum
    friend void CreateAndInitialize(uint32, uint32, const CPlatformContext&, uint32, MultiSampleType::Enum,
                                    unsigned int);
    friend void DestroyDevice();

public:
    // Names in this class are the Xbox 360 build's where it has the member; the rest are ours.
    bool m_initialized;
    uint32 m_gpuCount;
    uint32 m_forcedGpuCount;  // from CPlatformContext, 0 for none
    bool m_isATI;
    bool m_isNVIDIA;
    bool m_isNvAPIInitialized;
    uint64 m_dedicatedVideoMemory;
    SVideoMode m_videoMode;
    uint32 m_ownerThreadId;
    uint32 m_useDeferredContext;  // set to 0 by the constructor and by nothing else
    EMaxFrameInQueueForGPU m_maxFrameInQueueForGPU;
    uint64 unk_58[2];
    bool m_hasVideoModeOverride;
    SVideoMode m_videoModeOverride;
    CConstantBufferPool* m_constantBufferPool;
};
FC4_OFFSET(CRenderDevice, m_gpuCount, 0xc);
FC4_OFFSET(CRenderDevice, m_isATI, 0x14);
FC4_OFFSET(CRenderDevice, m_dedicatedVideoMemory, 0x18);
FC4_OFFSET(CRenderDevice, m_videoMode, 0x20);
FC4_OFFSET(CRenderDevice, m_ownerThreadId, 0x48);
FC4_OFFSET(CRenderDevice, m_useDeferredContext, 0x4c);
FC4_OFFSET(CRenderDevice, m_hasVideoModeOverride, 0x68);
FC4_OFFSET(CRenderDevice, m_videoModeOverride, 0x70);
FC4_OFFSET(CRenderDevice, m_constantBufferPool, 0x98);
FC4_SIZE(CRenderDevice, 0xa0);

// What drawing code gets: the calls that need a pass. There is one, for the one device.
class IDeviceObject {
public:
    void SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface);
    void SetDepthStencil(CSmartPtr<CSurface> surface);

    __forceinline ID3D11DeviceContext* GetD3D11DeviceContext() { return m_device->_GetD3D11DeviceContext(); }
    SStateCache* GetStateCache();  // our name; inline, in renderdeviced3d11.h

    CRenderDevice* m_device;
};

IDeviceObject& GetDeviceObject();
void CreateAndInitialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                         MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality);
void DestroyDevice();

FC4_EXTERN ID3D11DeviceContext* g_d3dImmediateContext;
}  // namespace Device3D

// What CreateAndInitialize is given (the PC build's layout; most names are ours).
class CPlatformContext {
public:
    void* m_hInstance;
    HWND m_hWnd;
    bool m_fullscreen;
    bool m_useDesktopResolution;  // take the largest attached display's size, and let each window's size rule
    bool m_isEditor;              // a guess: the window's style is left alone
    unsigned char unk_13;
    bool m_detectResolutions;
    const char* unk_18;
    HWND m_viewWindow;            // where to present, m_hWnd when null
    bool m_canChangeWindowStyle;
    float m_aspectRatio;          // for full screen
    unsigned char unk_30[8];
    uint32 m_gpuCount;
};
FC4_OFFSET(CPlatformContext, m_viewWindow, 0x20);
FC4_OFFSET(CPlatformContext, m_aspectRatio, 0x2c);
FC4_OFFSET(CPlatformContext, m_gpuCount, 0x38);
