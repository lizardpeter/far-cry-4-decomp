// CTexture: a 2D, cube or volume texture and the views made of it. Views are made on first use and kept until the
// texture dies or its resource is replaced.
#pragma once
#include "code/core/basic/smartptr.h"
#include "code/core/mem/dunianew.h"
#include "code/core/math/vector.h"
#include "code/graphicstoolbox/device3d/surface.h"
#include "external/d3d11/d3d11.h"
#include "external/gear/container/rbtree.h"

// What a view shows. The key of a texture's view maps is packed from it.
struct STextureResourceViewData {
    DXGI_FORMAT m_format;
    unsigned int m_mipLevel;
    unsigned int m_mipCount;  // 0: all of them
    unsigned int m_firstSlice;
    unsigned int m_sliceCount;
    bool m_isReadOnly;

    // 8 bits of format, 4 each of mip level, mip count and first slice, 8 of slice count, 1 of read-only: views that
    // differ only in the bits left out share a key.
    __forceinline uint32 GetKey() const {  // our name
        uint32 key = m_isReadOnly & 1;
        key = key << 8 | (m_sliceCount & 0xff);
        key = key << 4 | (m_firstSlice & 0xf);
        key = key << 4 | (m_mipCount & 0xf);
        key = key << 4 | (m_mipLevel & 0xf);
        return key << 8 | (m_format & 0xff);
    }
};
FC4_SIZE(STextureResourceViewData, 0x18);

namespace Device3D {
struct STextureLock {
    void* m_bits;
    uint32 m_pitch;
    uint32 m_slicePitch;
    uint32 m_width;
    uint32 m_height;
    uint32 m_depth;
    void* m_lockSource;
    bool m_readOnly;
};
FC4_SIZE(STextureLock, 0x30);

struct STextureUpdateDesc {
    bool m_useMipLevel;
    uint32 m_mipLevel;
    bool m_useRect;
    uint32 m_rectLeft;
    uint32 m_rectTop;
    uint32 m_rectRight;
    uint32 m_rectBottom;
    CubeMapFace::Enum m_cubeFace;
};
FC4_SIZE(STextureUpdateDesc, 0x20);

class CTexture {
public:
    DUNIA_NEW

    CTexture();
    ~CTexture();

    void Initialize(ID3D11Texture2D* texture);
    // The quality isn't used. A staging texture is readable and writable by the CPU and can't be bound.
    void Initialize(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format, bool useAsRenderTarget,
                    bool useAsStaging, MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality,
                    bool useAsShaderResource, int unused, unsigned int arraySize, bool useAsUnorderedAccess);
    void Initialize(const void* data, uint32 size, uint32 width, uint32 height, uint32 mipLevels,
                    SurfaceFormat::Enum format, const void* header);
    void Initialize(const void* data, uint32 size, const void* header, ColorSpace::Enum colorSpace, uint32 skipMips);
    void InitializeCubemapTexture(uint32 size, uint32 mipLevels, SurfaceFormat::Enum format, bool useAsRenderTarget,
                                  bool useAsDynamic);
    void InitializeVolumeTexture(uint32 width, uint32 height, uint32 depth, uint32 mipLevels, SurfaceFormat::Enum format,
                                 bool useAsStaging, bool useAsDynamic, bool useAsUnorderedAccess);
    void InitializeStagingTexture(CTexture* source);

    SurfaceFormat::Enum GetFormat();
    void GetSize(uint32& width, uint32& height);
    void GetSize(uint32& width, uint32& height, uint32& depth);  // the third is the array size of a 2D texture
    int GetNbMips();

    // Streaming: a level twice the size in front of the ones there are. The texture gets another resource.
    bool AddTopMip(const void* data, unsigned int size, const void* header, ColorSpace::Enum colorSpace);

    void CopyRect(CTexture* source, const STextureUpdateDesc& destDesc, const STextureUpdateDesc& sourceDesc,
                  bool useLinearFilter);
    void CopyRect(const STextureUpdateDesc& destDesc, const void* source, uint32 sourcePitch, uint32 sourceSlicePitch,
                  bool useLinearFilter, SurfaceFormat::Enum sourceFormat, uint32 flags);
    void CopyBox(const void* source, ndVec_tpl<int, 3> min, ndVec_tpl<int, 3> max, uint32 rowPitch, uint32 depthPitch);
    bool Lock(STextureLock& lock, uint32 level, bool readOnly);
    void Unlock(STextureLock& lock, uint32 level);

    void AddRef();
    void Release();

    CSmartPtr<CSurface> GetSurfaceLevel(unsigned int level);
    CSmartPtr<CSurface> GetSurfaceLevel(CubeMapFace::Enum face, unsigned int level);
    CTexture* GetTextureSlice(uint32 slice, bool copy);  // a texture of the slice, or for it alone
    CTexture* GetTexture2DArrayFromCubemap();

    ID3D11ShaderResourceView* GetShaderResourceView();
    ID3D11ShaderResourceView* GetShaderResourceView(uint32 level);
    ID3D11RenderTargetView* GetRenderTargetView();
    ID3D11DepthStencilView* GetDepthStencilView();
    ID3D11DepthStencilView* GetDepthStencilReadOnlyView();
    ID3D11UnorderedAccessView* GetUnorderedAccessView();
    ID3D11UnorderedAccessView* GetUnorderedAccessView(uint32 level);

    // m_nativeResource as what its dimension says it is.
    __forceinline ID3D11Texture2D* GetNativeTexture() const { return static_cast<ID3D11Texture2D*>(m_nativeResource); }
    __forceinline ID3D11Texture3D* GetNativeVolumeTexture() const { return static_cast<ID3D11Texture3D*>(m_nativeResource); }
    __forceinline uint32 GetFirstSlice() const { return m_firstSlice == ~0u ? 0 : m_firstSlice; }  // our name

private:
    friend class CSurface;
    FC4_EXTERN_MEMBER CTexture* ms_renderTargetCache;  // the last copy a lock of a render target was read from

    ID3D11ShaderResourceView* GetShaderResourceView(const STextureResourceViewData& data);
    ID3D11RenderTargetView* GetRenderTargetView(const STextureResourceViewData& data);
    ID3D11DepthStencilView* GetDepthStencilView(const STextureResourceViewData& data);
    ID3D11UnorderedAccessView* GetUnorderedAccessView(const STextureResourceViewData& data);
    void DestroyViews();

public:
    ID3D11Resource* m_nativeResource;
    SurfaceFormat::Enum m_format;
    uint32 m_refcount;  // interlocked
    bool m_isReusable;  // goes to the device's pool at its last release (CRenderDeviceD3D11::AddReusableTexture)
    DXGI_FORMAT m_nativeFormat;
    unsigned int m_arraySize;
    unsigned int m_firstSlice;  // ~0 unless the texture stands for one slice of another
    unsigned int m_bindFlags;
    unsigned int m_flags : 24;
    unsigned int m_isCubeMap : 1;
    unsigned int m_isVolume : 1;
    unsigned int unk_24 : 6;
    bool m_isMultiSampled;
    MultiSampleType::Enum m_multiSampleType;
    unsigned int m_multiSampleQuality;
    bool unk_34;
    ID3D11ShaderResourceView* m_shaderResourceView;  // of the whole texture; the reference is the map's, as for the others
    ID3D11RenderTargetView* m_renderTargetView;
    ID3D11DepthStencilView* m_depthStencilView;
    ID3D11DepthStencilView* m_depthStencilReadOnlyView;
    ID3D11UnorderedAccessView* m_unorderedAccessView;
    ndMap<uint32, ID3D11ShaderResourceView*> m_shaderResourceViews;  // by STextureResourceViewData::GetKey
    ndMap<uint32, ID3D11RenderTargetView*> m_renderTargetViews;
    ndMap<uint32, ID3D11DepthStencilView*> m_depthStencilViews;
    ndMap<uint32, ID3D11UnorderedAccessView*> m_unorderedAccessViews;
};
FC4_OFFSET(CTexture, m_refcount, 0xc);
FC4_OFFSET(CTexture, m_nativeFormat, 0x14);
FC4_OFFSET(CTexture, m_bindFlags, 0x20);
FC4_OFFSET(CTexture, m_isMultiSampled, 0x28);
FC4_OFFSET(CTexture, m_shaderResourceView, 0x38);
FC4_OFFSET(CTexture, m_unorderedAccessView, 0x58);
FC4_OFFSET(CTexture, m_shaderResourceViews, 0x60);
FC4_OFFSET(CTexture, m_unorderedAccessViews, 0xf0);
FC4_SIZE(CTexture, 0x120);

CTexture* CreateTexture(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format, bool useAsRenderTarget,
                        bool useAsStaging, MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality,
                        bool useAsShaderResource, int unused, uint32 arraySize, bool useAsUnorderedAccess, uint32 unused2,
                        bool unused3);
DXGI_FORMAT MakeFormatTypeless(DXGI_FORMAT format);
}  // namespace Device3D
