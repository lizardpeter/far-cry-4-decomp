// CRenderDeviceD3D11: the device over Direct3D 11. docs/device3d.md says how it creates, presents and resizes swap chains.
#pragma once
#include "code/graphicstoolbox/device3d/com_ptr.h"
#include "code/graphicstoolbox/device3d/device3d.h"
#include "code/platforms/windows/graphicstoolbox/device3d/statecache.h"

class CRenderStateCacheNative;

// Shader constants with the clip plane; the parts of IShaderParameterProvider and CShaderParameter<ndVec4f> it needs.
struct SUserClipPlaneParameterProvider {
    unsigned char m_provider[0x20];  // IShaderParameterProvider
    struct {
        void* m_vtable;
        short m_dirtyOffset;  // from this parameter to its dirty flag, in the provider
        ndVec4f m_value;
    } m_userClipPlane;

    __forceinline void SetUserClipPlane(const ndVec4f& plane) {  // our name
        reinterpret_cast<unsigned char*>(&m_userClipPlane)[m_userClipPlane.m_dirtyOffset] = 1;
        m_userClipPlane.m_value = plane;
    }
};
FC4_SIZE(SUserClipPlaneParameterProvider, 0x40);

namespace Device3D {
class CRenderDeviceD3D11 : public CRenderDevice {
public:
    class CSwapChain {
    public:
        __forceinline CSwapChain() : m_refcount(0), m_window(nullptr) {}
        CSwapChain& operator=(const CSwapChain& other);
        bool Update();  // inline

        uint32 m_refcount;  // 0: the slot is free
        com_ptr<IDXGISwapChain> m_swapChain;
        com_ptr<CTexture> m_texture;
        CSmartPtr<CSurface> m_surface;
        void* m_window;
        com_ptr<IDXGIOutput> m_output;
    };
    // Textures and staging copies kept for reuse, in std::deque<T, CMTSafeAllocator<T, CMTSafeHeap>>s.
    class CReusableTexture {
    public:
        CTexture* m_texture;
        D3D11_TEXTURE2D_DESC m_desc;
        uint32 m_expiryFrame;  // 500 frames after it was given back
    };
    class ReUsePair {
    public:
        __forceinline ReUsePair(ID3D11Texture2D* texture, uint32 expiryFrame) : m_texture(texture), m_expiryFrame(expiryFrame) {
            if (texture)
                texture->GetDesc(&m_desc);
        }

        ID3D11Texture2D* m_texture;
        D3D11_TEXTURE2D_DESC m_desc;
        uint32 m_expiryFrame;
    };
    struct SDeque {  // std::deque's layout in the VC10 runtime, for elements over 16 bytes: a block has one
        void* m_proxy;
        void** m_map;
        uint64 m_mapSize;
        uint64 m_offset;
        uint64 m_size;
        void* m_allocators[2];

        __forceinline void* Get(uint64 i) const { return m_map[m_mapSize <= i ? i - m_mapSize : i]; }  // i from m_offset
        __forceinline void* Front() const { return m_map[m_mapSize <= m_offset ? m_offset - m_mapSize : m_offset]; }
        __forceinline void PopFront() {
            if (!m_size)
                return;
            if (m_mapSize <= ++m_offset)
                m_offset = 0;
            if (--m_size == 0)
                m_offset = 0;
        }
    };

    DUNIA_NEW

    CTexture* CreateTexture(const void* data, uint32 size, const void* header, ColorSpace::Enum colorSpace,
                            uint32 skipMips) override;
    ID3D11Device* GetD3D11Device() override;
    ID3D11DeviceContext* _GetD3D11DeviceContext() override;
    ID3D11DeviceContext* GetD3D11ImmediateDeviceContext() override;
    void _SetViewport(uint32 x, uint32 y, uint32 width, uint32 height) override;
    void _GetViewport(uint32& x, uint32& y, uint32& width, uint32& height) override;
    void _SetDepthClipPlanes(float minZ, float maxZ) override;
    void _GetDepthClipPlanes(float& minZ, float& maxZ) override;
    void _Clear(const uint32 flags, const ndVec4f& color, float depth, uint32 stencil) override;
    void _BeginFrame() override;
    void _EndFrame() override;
    void _UnbindShaderResources() override;
    void Flip(const SFlipParams& params) override;
    unsigned int GetSwapChain(void* window) override;
    void ReleaseSwapChain(unsigned int handle) override;
    void OnResizeSwapChainSurfaces() override;
    CSmartPtr<CSurface> GetSwapChainSurface(unsigned int handle) override;
    EReadyLevel GetReadyLevel() override;
    bool ResetDevice() override;
    void ReInitialize(uint32 width, uint32 height, uint32 refreshRate, const CPlatformContext& context,
                      MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) override;
    void Initialize(uint32 width, uint32 height, const CPlatformContext& context, uint32 refreshRate,
                    MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality) override;
    void InitializeThread() override;
    void Release() override;
    int SetGammaRamp(float gamma, float brightness, float contrast) override;
    void _SetScissorTestEnabled(bool enabled) override;
    bool _GetScissorTestEnabled() override;
    void _SetScissorRect(int left, int top, int right, int bottom) override;
    void _GetScissorRect(int& left, int& top, int& right, int& bottom) override;
    void _SetUserClipPlaneEnabled(bool enabled) override;
    bool _GetUserClipPlaneEnabled() const override;
    void _SetUserClipPlane(const ndVec4f& plane) override;
    ndVec4f _GetUserClipPlane() const override;
    IShaderParameterProvider* _GetUserClipPlaneProvider() override;
    void SetWireframeMode(bool wireframe) override;
    void GetScreenToTexCoordMapping(Matrix44_tpl<float>& mapping, float width, float height) override;
    bool MustCorrectTexelToPixelMapping() override;
    void _ResetStreamSource(uint32 stream) override;
    using CRenderDevice::_SetDepthStencil;
    using CRenderDevice::_SetRenderTarget;
    void _SetRenderTarget(uint32 index, CSmartPtr<CSurface> surface) override;
    void _SetDepthStencil(CSmartPtr<CSurface> surface) override;
    CSmartPtr<CSurface> _GetRenderTarget(uint32 index) override;
    CSmartPtr<CSurface> _GetDepthStencil() override;
    void _ResolveColor(CSmartPtr<CSurface> surface, uint32 renderTarget, bool clear) override;
    void _ResolveColor(CTexture* texture, uint32 renderTarget, bool clear) override;
    void ResolveDepth(CSmartPtr<CSurface> dest) override;
    void ResolveDepth(CTexture* dest) override;
    void ResolveDepth(CSmartPtr<CSurface> source, CTexture* dest) override;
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
    void Suspend() override;
    void Resume() override;
    bool IsShaderModelSupported(uint32 major, uint32 minor) override;
    bool IsUAVSupported() override;
    bool IsAlphaToCoverageSupported() override;
    bool IsHardwareShadowMapCompareSupported() override;
    bool IsDepthTextureSupported() override;
    bool IsFetch4Supported() override;
    bool IsDepthTexture24Bits() override;
    bool IsVertexTextureFetchSupported() override;
    bool IsFloatingPointFilteringSupported() override;
    bool IsTextureArraySupported() override;
    bool Is10BitsARGBRTSurfaceSupported() override;
    bool Is10BitsARGBRTTextureSupported() override;
    bool IsWrapSupportedOnNonPow2() override;
    bool IsRenderTargetValid(SurfaceFormat::Enum format) override;
    bool IsMultithreadingSupported() override;
    bool IsConcurrentCreatesSupported() override;
    bool IsBC6BC7TextureSupported() override;
    bool IsVirtualTextureSupported() override;
    unsigned int GetNumberOfSamples() const override;
    bool IsInFullscreen() override;
    bool LazyIsInFullscreen() override;
    bool IsHDRMSAA2XSupported() const override;
    bool IsHDRMSAA4XSupported() const override;
    // Not in CRenderDevice's vtable, yet the renderer needs them.
    virtual SStateCache* GetStateCache();                                                    // +318
    virtual void SetViewportOffset(float x, float y, float width, float height);             // +320
    virtual void GetViewportOffset(float& x, float& y, float& width, float& height);         // +328
    virtual void _BeginComputeShader();                                                      // +330
    virtual void _EndComputeShader();                                                        // +338, the last

    void ResizeSwapChainSurfaces();
    void UpdateIsInFullscreen();
    void UpdateIsBorderless();
    void Update(ID3D11Texture2D* dest, ID3D11Texture2D* source, const STextureUpdateDesc& destDesc,
                const STextureUpdateDesc& sourceDesc, bool useLinearFilter);
    // Always the immediate context, whatever thread the caller is on. Both of each read the resource's description for a
    // check that isn't in this build.
    template <class Resource, class Desc>
    __forceinline HRESULT Map(Resource* resource, unsigned int subresource, D3D11_MAP mapType, D3D11_MAPPED_SUBRESOURCE& mapped,
                              unsigned int flags = 0) {
        Desc desc;
        resource->GetDesc(&desc);
        return GetD3D11ImmediateDeviceContext()->Map(resource, subresource, mapType, flags, &mapped);
    }
    void Unmap(ID3D11Buffer* buffer, unsigned int subresource);
    void Unmap(ID3D11Texture2D* texture, unsigned int subresource);
    CTexture* FindReusableTexture(const D3D11_TEXTURE2D_DESC& desc);
    void AddReusableTexture(CTexture& texture);
    ID3D11Texture2D* FindStagingTexture(D3D11_MAPPED_SUBRESOURCE& mapped, const D3D11_TEXTURE2D_DESC& desc);

    __forceinline static CRenderDeviceD3D11* GetInstance() { return static_cast<CRenderDeviceD3D11*>(ms_instance); }

private:
    friend void CreateAndInitialize(uint32, uint32, const CPlatformContext&, uint32, MultiSampleType::Enum, unsigned int);
    friend void DestroyDevice();
    friend class CRenderDeviceVulkan;  // enhanced/vulkan

    CRenderDeviceD3D11();
    ~CRenderDeviceD3D11();
    void SetupVideoMode(uint32 width, uint32 height, uint32 refreshRate, const CPlatformContext& context,
                        MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality);
    void SetupMultisampling(uint32 width, uint32 height, const CPlatformContext& context,
                            MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality);
    void FlushRenderTargetAndDepthStencil();
    void UpdateViewport();
    void Resolve(CSmartPtr<CSurface> source, CTexture* dest, unsigned int x, unsigned int y);
    void SetFullscreen(CSwapChain& swapChain, bool fullscreen);  // our name; inline

public:
    com_ptr<IDXGIFactory> m_dxgiFactory;
    ID3D11Device* m_d3dDevice;
    ID3D11DeviceContext* m_d3dDeferredContext;  // made, and never used or released
    SStateCache* m_stateCache;
    CRenderStateCacheNative* m_renderStateCache;
    bool m_isInFullscreen;
    EReadyLevel m_readyLevel;
    DXGI_SWAP_CHAIN_DESC m_swapChainDesc;
    HWND m_mainWindow;
    HWND m_viewWindow;
    D3D11_VIEWPORT m_viewport;
    float m_viewportOffset[4];  // added to its position and size
    bool m_dirtyViewport;       // written, never read
    RECT m_scissorRect;
    bool m_scissorEnabled;
    bool m_hasPendingClear;
    uint32 m_clearFlags;
    ndVec4f m_clearColor;
    float m_clearDepth;
    unsigned char m_clearStencil;
    CSmartPtr<CSurface> m_renderTargets[5];
    CSmartPtr<CSurface> m_depthStencil;
    bool m_hasBegunFrame;
    bool m_useWindowSize;  // each swap chain is as large as its window, and there is no full screen
    MultiSampleType::Enum m_multiSampleType;
    unsigned int m_multiSampleQuality;
    unsigned int m_sampleCount;
    bool m_driverCommandLists;
    bool m_driverConcurrentCreates;
    SUserClipPlaneParameterProvider* m_userClipPlaneProvider;
    bool m_userClipPlaneEnabled;
    ndVec4f m_userClipPlane;
    uint32 m_shaderModelMinor;
    uint32 m_shaderModelMajor;  // 10 or 11, the feature level
    SDeque m_reusableTextures;  // of CReusableTexture, oldest first
    SDeque m_stagingTextures;   // of ReUsePair
    ndVector<CSwapChain> m_swapChains;
    bool m_wasFullscreen;
    bool m_wasBorderless;
    bool m_mustResizeWindow;
    bool m_canChangeWindowStyle;
};
FC4_SIZE(CRenderDeviceD3D11::CSwapChain, 0x30);
FC4_SIZE(CRenderDeviceD3D11::CReusableTexture, 0x38);
FC4_SIZE(CRenderDeviceD3D11::ReUsePair, 0x38);
FC4_SIZE(CRenderDeviceD3D11::SDeque, 0x38);
FC4_OFFSET(CRenderDeviceD3D11, m_dxgiFactory, 0xa0);
FC4_OFFSET(CRenderDeviceD3D11, m_isInFullscreen, 0xc8);
FC4_OFFSET(CRenderDeviceD3D11, m_swapChainDesc, 0xd0);
FC4_OFFSET(CRenderDeviceD3D11, m_mainWindow, 0x118);
FC4_OFFSET(CRenderDeviceD3D11, m_viewport, 0x128);
FC4_OFFSET(CRenderDeviceD3D11, m_dirtyViewport, 0x150);
FC4_OFFSET(CRenderDeviceD3D11, m_scissorEnabled, 0x164);
FC4_OFFSET(CRenderDeviceD3D11, m_clearColor, 0x170);
FC4_OFFSET(CRenderDeviceD3D11, m_renderTargets, 0x188);
FC4_OFFSET(CRenderDeviceD3D11, m_depthStencil, 0x1b0);
FC4_OFFSET(CRenderDeviceD3D11, m_useWindowSize, 0x1b9);
FC4_OFFSET(CRenderDeviceD3D11, m_sampleCount, 0x1c4);
FC4_OFFSET(CRenderDeviceD3D11, m_userClipPlaneProvider, 0x1d0);
FC4_OFFSET(CRenderDeviceD3D11, m_shaderModelMajor, 0x1f4);
FC4_OFFSET(CRenderDeviceD3D11, m_reusableTextures, 0x1f8);
FC4_OFFSET(CRenderDeviceD3D11, m_swapChains, 0x268);
FC4_OFFSET(CRenderDeviceD3D11, m_canChangeWindowStyle, 0x27b);
FC4_SIZE(CRenderDeviceD3D11, 0x280);

__forceinline SStateCache* IDeviceObject::GetStateCache() {
    return static_cast<CRenderDeviceD3D11*>(m_device)->GetStateCache();
}

// SurfaceFormat::Enum to DXGI_FORMAT.
extern const DXGI_FORMAT nativeSurfaceFormat[SurfaceFormat::Count] __asm__("nativeSurfaceFormat");
// The format a depth texture is read through, or the format's own.
__forceinline DXGI_FORMAT GetShaderResourceFormat(SurfaceFormat::Enum format) {  // our name
    switch (format) {
    case SurfaceFormat::D16_UNORM: return DXGI_FORMAT_R16_UNORM;
    case SurfaceFormat::D24_UNORM_S8_UINT: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    case SurfaceFormat::D24_FLOAT_S8_UINT: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    case SurfaceFormat::D32_FLOAT: return DXGI_FORMAT_R32_FLOAT;
    case SurfaceFormat::D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
    default: return nativeSurfaceFormat[format];
    }
}
// One mip level (a DirectX::Image) into a mapped texture, whose rows can be longer or shorter. Our name.
template <class Image> __forceinline void CopyRows(const D3D11_MAPPED_SUBRESOURCE& mapped, const Image& image) {
    const uint32 rowPitch = image.rowPitch;
    const uint32 bytes = mapped.RowPitch < rowPitch ? mapped.RowPitch : rowPitch;
    char* to = static_cast<char*>(mapped.pData);
    const unsigned char* from = image.pixels;
    for (uint32 rows = static_cast<uint32>(image.slicePitch) / rowPitch; rows; --rows) {
        memcpy(to, from, bytes);
        from += rowPitch;
        to += mapped.RowPitch;
    }
}
__forceinline SurfaceFormat::Enum GetSurfaceFormat(DXGI_FORMAT format) {  // our name; the first that maps to it
    for (unsigned int i = 0; i < SurfaceFormat::Count; ++i) {
        if (nativeSurfaceFormat[i] == format)
            return static_cast<SurfaceFormat::Enum>(i);
    }
    return SurfaceFormat::Unknown;
}
}  // namespace Device3D
