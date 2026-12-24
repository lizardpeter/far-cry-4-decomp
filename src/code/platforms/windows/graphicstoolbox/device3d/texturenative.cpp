#include "code/graphicstoolbox/device3d/texture.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"
#include "code/platforms/windows/graphicstoolbox/device3d/resourceviewhelpers.h"
#include "external/directxtex/directxtex.h"

namespace Device3D {
// 1825ED3E0
const DXGI_FORMAT nativeSurfaceFormat[SurfaceFormat::Count] = {
    DXGI_FORMAT_B8G8R8A8_UNORM,        // B8G8R8A8_UNORM
    DXGI_FORMAT_B8G8R8A8_UNORM,        // B8G8R8A8_UNORM_LINEAR
    DXGI_FORMAT_B8G8R8A8_UNORM,        // B8G8R8A8_UNORM_LINEAR_NOTTYPELESS
    DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,   // B8G8R8A8_UNORM_SRGB
    DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,   // B8G8R8A8_UNORM_SRGB_LINEAR
    DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,   // B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS
    DXGI_FORMAT_B8G8R8X8_UNORM,        // B8G8R8X8_UNORM
    DXGI_FORMAT_B8G8R8X8_UNORM,        // B8G8R8X8_UNORM_LINEAR
    DXGI_FORMAT_B8G8R8X8_UNORM_SRGB,   // B8G8R8X8_UNORM_SRGB
    DXGI_FORMAT_R8G8B8A8_UNORM,        // R8G8B8A8_UNORM
    DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,   // R8G8B8A8_UNORM_SRGB
    DXGI_FORMAT_R8G8B8A8_SNORM,        // R8G8B8A8_SNORM
    DXGI_FORMAT_R8G8B8A8_UINT,         // R8G8B8A8_UINT
    DXGI_FORMAT_R8G8B8A8_SINT,         // R8G8B8A8_SINT
    DXGI_FORMAT_BC1_UNORM,             // BC1_UNORM
    DXGI_FORMAT_BC1_UNORM,             // BC1_UNORM_LINEAR
    DXGI_FORMAT_BC1_UNORM_SRGB,        // BC1_UNORM_SRGB
    DXGI_FORMAT_BC2_UNORM,             // BC2_UNORM
    DXGI_FORMAT_BC2_UNORM_SRGB,        // BC2_UNORM_SRGB
    DXGI_FORMAT_BC3_UNORM,             // BC3_UNORM
    DXGI_FORMAT_BC3_UNORM,             // BC3_UNORM_LINEAR
    DXGI_FORMAT_BC3_UNORM_SRGB,        // BC3_UNORM_SRGB
    DXGI_FORMAT_BC4_UNORM,             // BC4_UNORM
    DXGI_FORMAT_BC5_UNORM,             // BC5_UNORM
    DXGI_FORMAT_BC6H_SF16,             // BC6H_SF16
    DXGI_FORMAT_BC6H_UF16,             // BC6H_UF16
    DXGI_FORMAT_BC7_UNORM,             // BC7_UNORM
    DXGI_FORMAT_BC7_UNORM_SRGB,        // BC7_UNORM_SRGB
    DXGI_FORMAT_D16_UNORM,             // D16_UNORM
    DXGI_FORMAT_D24_UNORM_S8_UINT,     // D24_UNORM_S8_UINT
    DXGI_FORMAT_D24_UNORM_S8_UINT,     // D24_FLOAT_S8_UINT
    DXGI_FORMAT_D32_FLOAT,             // D32_FLOAT
    DXGI_FORMAT_D32_FLOAT_S8X24_UINT,  // D32_FLOAT_S8X24_UINT
    DXGI_FORMAT_R8_UNORM,              // R8_UNORM
    DXGI_FORMAT_R8_SNORM,              // R8_SNORM
    DXGI_FORMAT_R8_UNORM,              // R8_UNORM_LINEAR
    DXGI_FORMAT_R8_UINT,               // R8_UINT
    DXGI_FORMAT_A8_UNORM,              // A8_UNORM
    DXGI_FORMAT_A8_UNORM,              // A8_UNORM_LINEAR
    DXGI_FORMAT_R16_FLOAT,             // R16_FLOAT
    DXGI_FORMAT_R16_UNORM,             // R16_UNORM
    DXGI_FORMAT_R32_FLOAT,             // R32_FLOAT
    DXGI_FORMAT_R32_FLOAT,             // R32_FLOAT_LINEAR
    DXGI_FORMAT_R32_UINT,              // R32_UINT
    DXGI_FORMAT_R32_UINT,              // R32_UINT_LINEAR
    DXGI_FORMAT_R8G8_UNORM,            // A8L8_UNORM_LINEAR
    DXGI_FORMAT_R8G8_UNORM,            // R8G8_UNORM
    DXGI_FORMAT_R8G8_UNORM,            // R8G8_UNORM_LINEAR
    DXGI_FORMAT_R16G16_UNORM,          // R16G16_UNORM
    DXGI_FORMAT_R16G16_UNORM,          // R16G16_UNORM_LINEAR
    DXGI_FORMAT_R16G16_FLOAT,          // R16G16_FLOAT
    DXGI_FORMAT_R16G16_UINT,           // R16G16_UINT
    DXGI_FORMAT_R32G32_FLOAT,          // R32G32_FLOAT
    DXGI_FORMAT_R10G10B10A2_UNORM,     // R10G10B10A2_UNORM
    DXGI_FORMAT_R11G11B10_FLOAT,       // R11G11B10_FLOAT
    DXGI_FORMAT_R16G16B16A16_UNORM,    // R16G16B16A16_UNORM
    DXGI_FORMAT_R16G16B16A16_UINT,     // R16G16B16A16_UINT
    DXGI_FORMAT_R16G16B16A16_FLOAT,    // R16G16B16A16_FLOAT
    DXGI_FORMAT_R16G16B16A16_FLOAT,    // R16G16B16A16_FLOAT_LINEAR
    DXGI_FORMAT_R16G16B16A16_FLOAT,    // R16G16B16A16_FLOAT_64
    DXGI_FORMAT_R32G32_UINT,           // R32G32_UINT
    DXGI_FORMAT_R32G32B32A32_FLOAT,    // R32G32B32A32_FLOAT
    DXGI_FORMAT_R32G32B32A32_UINT,     // R32G32B32A32_UINT
    DXGI_FORMAT_UNKNOWN,               // Unknown
};

// 180178390  code/platforms/xenon/graphicstoolbox/device3d/texturenative.cpp:967 on the Xbox 360, as the rest of the class
void CTexture::AddRef() { __atomic_add_fetch(&m_refcount, 1, __ATOMIC_SEQ_CST); }

// 18017ADA0
void CTexture::Initialize(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format,
                          bool useAsRenderTarget, bool useAsStaging, MultiSampleType::Enum multiSampleType,
                          unsigned int, bool useAsShaderResource, int, unsigned int arraySize,
                          bool useAsUnorderedAccess) {
    m_bindFlags = !useAsStaging && useAsShaderResource ? D3D11_BIND_SHADER_RESOURCE : 0;
    switch (format) {
        case SurfaceFormat::D16_UNORM:
        case SurfaceFormat::D24_UNORM_S8_UINT:
        case SurfaceFormat::D24_FLOAT_S8_UINT:
        case SurfaceFormat::D32_FLOAT:
        case SurfaceFormat::D32_FLOAT_S8X24_UINT: m_bindFlags |= D3D11_BIND_DEPTH_STENCIL; break;
        default:
            if (useAsRenderTarget)
                m_bindFlags |= D3D11_BIND_RENDER_TARGET;
            break;
    }
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;

    D3D11_TEXTURE2D_DESC desc;
    switch (multiSampleType) {
        case MultiSampleType::None: desc.SampleDesc.Count = 1; break;
        case MultiSampleType::NonMaskable: desc.SampleDesc.Count = 0; break;
        case MultiSampleType::Samples2: desc.SampleDesc.Count = 2; break;
        case MultiSampleType::Samples4: desc.SampleDesc.Count = 4; break;
        case MultiSampleType::Samples8: desc.SampleDesc.Count = 8; break;
        case MultiSampleType::Samples16: desc.SampleDesc.Count = 16; break;
    }
    desc.SampleDesc.Quality = 0;
    m_multiSampleType = multiSampleType;
    m_multiSampleQuality = 0;
    m_isMultiSampled = multiSampleType != MultiSampleType::None;
    m_format = format;
    m_nativeFormat = nativeSurfaceFormat[format];
    m_arraySize = arraySize;

    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = mipLevels;
    desc.ArraySize = arraySize;
    desc.Format = MakeFormatTypeless(m_nativeFormat);
    desc.Usage = useAsStaging ? D3D11_USAGE_STAGING : D3D11_USAGE_DEFAULT;
    desc.BindFlags = m_bindFlags;
    desc.CPUAccessFlags = useAsStaging ? D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE : 0;
    desc.MiscFlags = 0;
    ID3D11Texture2D* texture = nullptr;
    const HRESULT result = CRenderDevice::GetInstance()->GetD3D11Device()->CreateTexture2D(&desc, nullptr, &texture);
    m_nativeResource = result < 0 ? nullptr : texture;
}

// 18017B070
void CTexture::InitializeVolumeTexture(uint32 width, uint32 height, uint32 depth, uint32 mipLevels,
                                       SurfaceFormat::Enum format, bool useAsStaging, bool useAsDynamic,
                                       bool useAsUnorderedAccess) {
    m_format = format;
    m_nativeFormat = nativeSurfaceFormat[format];
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;  // for a staging texture too, which Direct3D then refuses
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;

    D3D11_TEXTURE3D_DESC desc;
    desc.Width = width;
    desc.Height = height;
    desc.Depth = depth;
    desc.MipLevels = mipLevels;
    desc.Format = MakeFormatTypeless(m_nativeFormat);
    desc.Usage = useAsStaging ? D3D11_USAGE_STAGING : useAsDynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
    desc.BindFlags = m_bindFlags;
    desc.CPUAccessFlags = useAsStaging   ? D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE
                          : useAsDynamic ? D3D11_CPU_ACCESS_WRITE
                                         : 0;
    desc.MiscFlags = 0;
    ID3D11Texture3D* texture = nullptr;
    if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateTexture3D(&desc, nullptr, &texture) < 0) {
        m_nativeResource = nullptr;
        return;
    }
    m_nativeResource = texture;
    m_isVolume = true;
}

// 18017B2F0
void CTexture::Initialize(ID3D11Texture2D* texture) {
    texture->AddRef();
    m_nativeResource = texture;
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    m_nativeFormat = desc.Format;
    m_isMultiSampled = desc.SampleDesc.Count > 1;
    m_format = GetSurfaceFormat(desc.Format);
    m_bindFlags = desc.BindFlags;
}

// 18017B380
bool CTexture::Lock(STextureLock& lock, uint32 level, bool readOnly) {
    lock.m_bits = nullptr;
    CRenderStats::Increment(CRenderStats::GetInstance()->m_textureLockCount);
    ID3D11Texture2D* texture = GetNativeTexture();
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    const D3D11_MAP mapType = readOnly                            ? D3D11_MAP_READ
                              : desc.Usage == D3D11_USAGE_DYNAMIC ? D3D11_MAP_WRITE_DISCARD
                                                                  : D3D11_MAP_WRITE;
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (CRenderDeviceD3D11::GetInstance()->Map<ID3D11Texture2D, D3D11_TEXTURE2D_DESC>(
            texture, GetFirstSlice() * desc.MipLevels + level, mapType, mapped) < 0)
        return false;
    lock.m_lockSource = nullptr;
    lock.m_readOnly = readOnly;
    lock.m_bits = mapped.pData;
    lock.m_depth = 0;
    lock.m_pitch = mapped.RowPitch;
    lock.m_slicePitch = 0;
    lock.m_width = desc.Width;  // of the first level, whichever was locked
    lock.m_height = desc.Height;
    return true;
}

// 18017B4B0
void CTexture::GetSize(uint32& width, uint32& height) {
    D3D11_TEXTURE2D_DESC desc;
    GetNativeTexture()->GetDesc(&desc);
    width = desc.Width;
    height = desc.Height;
}

// 18017B4F0
void CTexture::GetSize(uint32& width, uint32& height, uint32& depth) {
    if (m_isVolume) {
        D3D11_TEXTURE3D_DESC desc;
        GetNativeVolumeTexture()->GetDesc(&desc);
        width = desc.Width;
        height = desc.Height;
        depth = desc.Depth;
    } else {
        D3D11_TEXTURE2D_DESC desc;
        GetNativeTexture()->GetDesc(&desc);
        width = desc.Width;
        height = desc.Height;
        depth = desc.ArraySize;
    }
}

// 18017B570
SurfaceFormat::Enum CTexture::GetFormat() { return GetSurfaceFormat(m_nativeFormat); }

// 18017B5A0
void CTexture::CopyRect(CTexture* source, const STextureUpdateDesc& destDesc, const STextureUpdateDesc& sourceDesc,
                        bool useLinearFilter) {
    const STextureUpdateDesc destCopy = destDesc, sourceCopy = sourceDesc;
    CRenderDeviceD3D11::GetInstance()->Update(GetNativeTexture(), source->GetNativeTexture(), destCopy, sourceCopy,
                                              useLinearFilter);
}

// 18017B740
int CTexture::GetNbMips() {
    if (m_isVolume) {
        D3D11_TEXTURE3D_DESC desc;
        GetNativeVolumeTexture()->GetDesc(&desc);
        return desc.MipLevels;
    }
    D3D11_TEXTURE2D_DESC desc;
    GetNativeTexture()->GetDesc(&desc);
    return desc.MipLevels;
}

// 180180FD0
void CTexture::CopyBox(const void* source, ndVec_tpl<int, 3> min, ndVec_tpl<int, 3> max, uint32 rowPitch,
                       uint32 depthPitch) {
    D3D11_BOX box;
    box.left = min.x;
    box.top = min.y;
    box.front = min.z;
    box.right = max.x;
    box.bottom = max.y;
    box.back = max.z;
    D3D11_TEXTURE3D_DESC desc;
    GetNativeVolumeTexture()->GetDesc(&desc);  // not used
    CRenderDevice::GetInstance()->_GetD3D11DeviceContext()->UpdateSubresource(m_nativeResource, 0, &box, source,
                                                                              rowPitch, depthPitch);
}

// 180181070
CSmartPtr<CSurface> CTexture::GetSurfaceLevel(unsigned int level) { return CreateSurfaceFromTexture(this, level); }

// 180181090
CSmartPtr<CSurface> CTexture::GetSurfaceLevel(CubeMapFace::Enum face, unsigned int level) {
    return CreateSurfaceFromTexture(this, face, level);
}

template <class ViewMap>
__forceinline void ReleaseViews(ViewMap& views) {  // our name
    for (auto i = views.Begin(); i != views.End(); ++i) {
        if (i->second) {
            i->second->Release();
            i->second = nullptr;
        }
    }
    views.Clear();
}

// 1801810B0
void CTexture::DestroyViews() {
    m_shaderResourceView = nullptr;
    m_renderTargetView = nullptr;
    m_depthStencilView = nullptr;
    m_depthStencilReadOnlyView = nullptr;
    m_unorderedAccessView = nullptr;
    ReleaseViews(m_shaderResourceViews);
    ReleaseViews(m_renderTargetViews);
    ReleaseViews(m_depthStencilViews);
    ReleaseViews(m_unorderedAccessViews);
}

// 1801854A0
CTexture::~CTexture() {
    if (m_nativeResource) {
        m_nativeResource->Release();
        m_nativeResource = nullptr;
    }
    DestroyViews();
}

// 180186800
CTexture::CTexture()
    : m_nativeResource(nullptr),
      m_refcount(1),
      m_isReusable(false),
      m_nativeFormat(DXGI_FORMAT_UNKNOWN),
      m_arraySize(1),
      m_firstSlice(~0u),
      m_bindFlags(0),
      m_flags(0),
      m_isCubeMap(false),
      m_isVolume(false),
      unk_24(0),
      m_isMultiSampled(false),
      m_multiSampleType(MultiSampleType::None),
      m_multiSampleQuality(0),
      unk_34(false),
      m_shaderResourceView(nullptr),
      m_renderTargetView(nullptr),
      m_depthStencilView(nullptr),
      m_depthStencilReadOnlyView(nullptr),
      m_unorderedAccessView(nullptr) {}

// The view of a map with this key, or null (our name: inlined).
template <class ViewMap>
__forceinline auto* FindView(ViewMap& views, uint32 key) {
    auto i = views.Find(key);
    return i != views.End() ? &i->second : nullptr;
}

// 180186B50
ID3D11ShaderResourceView* CTexture::GetShaderResourceView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11ShaderResourceView** existing = FindView(m_shaderResourceViews, key))
        return *existing;

    STextureDimensionInfo info = {};
    ResourceViewHelpers::GetTextureDimensionInfo(m_nativeResource, m_isCubeMap, info);
    D3D_SRV_DIMENSION dimension = D3D11_SRV_DIMENSION_UNKNOWN;
    if (info.m_dimension == STextureDimensionInfo::Texture1D) {
        dimension = info.m_arraySize > 1 ? D3D11_SRV_DIMENSION_TEXTURE1DARRAY : D3D11_SRV_DIMENSION_TEXTURE1D;
    } else if (info.m_dimension == STextureDimensionInfo::Texture2D) {
        if (info.m_isMultiSampled)
            dimension = info.m_arraySize > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY : D3D11_SRV_DIMENSION_TEXTURE2DMS;
        else if (info.m_isCubeMap)
            dimension = info.m_arraySize > 6 ? D3D11_SRV_DIMENSION_TEXTURECUBEARRAY : D3D11_SRV_DIMENSION_TEXTURECUBE;
        else
            dimension = info.m_arraySize > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DARRAY : D3D11_SRV_DIMENSION_TEXTURE2D;
    } else if (info.m_dimension == STextureDimensionInfo::Texture3D) {
        dimension = D3D11_SRV_DIMENSION_TEXTURE3D;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC desc;
    ResourceViewHelpers::FillSRVDesc(data, dimension, desc);
    ID3D11ShaderResourceView* view = nullptr;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateShaderResourceView(m_nativeResource, &desc, &view);
    m_shaderResourceViews[key] = view;
    return view;
}

// 180186CF0
ID3D11RenderTargetView* CTexture::GetRenderTargetView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11RenderTargetView** existing = FindView(m_renderTargetViews, key))
        return *existing;

    STextureDimensionInfo info = {};
    ResourceViewHelpers::GetTextureDimensionInfo(m_nativeResource, m_isCubeMap, info);
    D3D11_RENDER_TARGET_VIEW_DESC desc;
    desc.Format = data.m_format;
    desc.ViewDimension = D3D11_RTV_DIMENSION_UNKNOWN;
    if (info.m_dimension == STextureDimensionInfo::Texture1D) {
        desc.ViewDimension = info.m_arraySize > 1 ? D3D11_RTV_DIMENSION_TEXTURE1DARRAY : D3D11_RTV_DIMENSION_TEXTURE1D;
    } else if (info.m_dimension == STextureDimensionInfo::Texture2D) {
        if (info.m_isMultiSampled)
            desc.ViewDimension =
                info.m_arraySize > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY : D3D11_RTV_DIMENSION_TEXTURE2DMS;
        else
            desc.ViewDimension =
                info.m_arraySize > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DARRAY : D3D11_RTV_DIMENSION_TEXTURE2D;
    } else if (info.m_dimension == STextureDimensionInfo::Texture3D) {
        desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
    }
    switch (desc.ViewDimension) {
        case D3D11_RTV_DIMENSION_TEXTURE1D:
        case D3D11_RTV_DIMENSION_TEXTURE2D: desc.Texture2D.MipSlice = data.m_mipLevel; break;
        case D3D11_RTV_DIMENSION_TEXTURE1DARRAY:
        case D3D11_RTV_DIMENSION_TEXTURE2DARRAY:
            desc.Texture2DArray.MipSlice = data.m_mipLevel;
            desc.Texture2DArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DArray.ArraySize = data.m_sliceCount;
            break;
        case D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY:
            desc.Texture2DMSArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DMSArray.ArraySize = data.m_sliceCount;
            break;
        case D3D11_RTV_DIMENSION_TEXTURE3D:
            desc.Texture3D.MipSlice =
                data.m_mipLevel;  // FirstWSlice and WSize are left as they are: whatever was there
            break;
        default: break;
    }
    ID3D11RenderTargetView* view = nullptr;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateRenderTargetView(m_nativeResource, &desc, &view);
    m_renderTargetViews[key] = view;
    return view;
}

// 180186EC0
ID3D11DepthStencilView* CTexture::GetDepthStencilView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11DepthStencilView** existing = FindView(m_depthStencilViews, key))
        return *existing;

    STextureDimensionInfo info = {};
    ResourceViewHelpers::GetTextureDimensionInfo(m_nativeResource, m_isCubeMap, info);
    D3D11_DEPTH_STENCIL_VIEW_DESC desc;
    desc.Format = data.m_format;
    desc.ViewDimension = D3D11_DSV_DIMENSION_UNKNOWN;
    if (info.m_dimension == STextureDimensionInfo::Texture1D) {
        desc.ViewDimension = info.m_arraySize > 1 ? D3D11_DSV_DIMENSION_TEXTURE1DARRAY : D3D11_DSV_DIMENSION_TEXTURE1D;
    } else if (info.m_dimension == STextureDimensionInfo::Texture2D) {
        if (info.m_isMultiSampled)
            desc.ViewDimension =
                info.m_arraySize > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY : D3D11_DSV_DIMENSION_TEXTURE2DMS;
        else
            desc.ViewDimension =
                info.m_arraySize > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DARRAY : D3D11_DSV_DIMENSION_TEXTURE2D;
    }
    desc.Flags = data.m_isReadOnly ? D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL : 0;
    switch (desc.ViewDimension) {
        case D3D11_DSV_DIMENSION_TEXTURE1D:
        case D3D11_DSV_DIMENSION_TEXTURE2D: desc.Texture2D.MipSlice = data.m_mipLevel; break;
        case D3D11_DSV_DIMENSION_TEXTURE1DARRAY:
        case D3D11_DSV_DIMENSION_TEXTURE2DARRAY:
            desc.Texture2DArray.MipSlice = data.m_mipLevel;
            desc.Texture2DArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DArray.ArraySize = data.m_sliceCount;
            break;
        case D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY:
            desc.Texture2DMSArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DMSArray.ArraySize = data.m_sliceCount;
            break;
        default: break;
    }
    ID3D11DepthStencilView* view = nullptr;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateDepthStencilView(m_nativeResource, &desc, &view);
    m_depthStencilViews[key] = view;
    return view;
}

// 180187060
ID3D11UnorderedAccessView* CTexture::GetUnorderedAccessView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11UnorderedAccessView** existing = FindView(m_unorderedAccessViews, key))
        return *existing;

    STextureDimensionInfo info = {};
    ResourceViewHelpers::GetTextureDimensionInfo(m_nativeResource, m_isCubeMap, info);
    D3D11_UNORDERED_ACCESS_VIEW_DESC desc;
    desc.Format = data.m_format;
    desc.ViewDimension = D3D11_UAV_DIMENSION_UNKNOWN;
    if (info.m_dimension == STextureDimensionInfo::Texture1D)
        desc.ViewDimension = info.m_arraySize > 1 ? D3D11_UAV_DIMENSION_TEXTURE1DARRAY : D3D11_UAV_DIMENSION_TEXTURE1D;
    else if (info.m_dimension == STextureDimensionInfo::Texture2D)
        desc.ViewDimension = info.m_arraySize > 1 ? D3D11_UAV_DIMENSION_TEXTURE2DARRAY : D3D11_UAV_DIMENSION_TEXTURE2D;
    else if (info.m_dimension == STextureDimensionInfo::Texture3D)
        desc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE3D;
    switch (desc.ViewDimension) {
        case D3D11_UAV_DIMENSION_TEXTURE1D:
        case D3D11_UAV_DIMENSION_TEXTURE2D: desc.Texture2D.MipSlice = data.m_mipLevel; break;
        case D3D11_UAV_DIMENSION_TEXTURE1DARRAY:
        case D3D11_UAV_DIMENSION_TEXTURE2DARRAY:
        case D3D11_UAV_DIMENSION_TEXTURE3D:
            desc.Texture2DArray.MipSlice = data.m_mipLevel;
            desc.Texture2DArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DArray.ArraySize = data.m_sliceCount;
            break;
        default: break;
    }
    ID3D11UnorderedAccessView* view = nullptr;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateUnorderedAccessView(m_nativeResource, &desc, &view);
    m_unorderedAccessViews[key] = view;
    return view;
}

// 1801888F0
ID3D11ShaderResourceView* CTexture::GetShaderResourceView() {
    if (!m_shaderResourceView) {
        STextureResourceViewData data;
        data.m_format = GetShaderResourceFormat(m_format);
        data.m_mipLevel = 0;
        data.m_mipCount = 0;
        data.m_firstSlice = GetFirstSlice();
        data.m_sliceCount = m_firstSlice == ~0u ? m_arraySize : 1;
        data.m_isReadOnly = false;
        m_shaderResourceView = GetShaderResourceView(data);
    }
    return m_shaderResourceView;
}

// 1801889A0
ID3D11ShaderResourceView* CTexture::GetShaderResourceView(uint32 level) {
    STextureResourceViewData data;
    data.m_format = GetShaderResourceFormat(m_format);
    data.m_mipLevel = level;
    data.m_mipCount = 1;
    data.m_firstSlice = GetFirstSlice();
    data.m_sliceCount = m_firstSlice == ~0u ? m_arraySize : 1;
    data.m_isReadOnly = false;
    return GetShaderResourceView(data);
}

// 180188A50
ID3D11DepthStencilView* CTexture::GetDepthStencilView() {
    if (!m_depthStencilView) {
        STextureResourceViewData data;
        data.m_format = nativeSurfaceFormat[m_format];
        data.m_mipLevel = 0;
        data.m_mipCount = 0;
        data.m_firstSlice = GetFirstSlice();
        data.m_sliceCount = 1;
        data.m_isReadOnly = false;
        m_depthStencilView = GetDepthStencilView(data);
    }
    return m_depthStencilView;
}

// 180188AC0
ID3D11DepthStencilView* CTexture::GetDepthStencilReadOnlyView() {
    if (!m_depthStencilReadOnlyView) {
        STextureResourceViewData data;
        data.m_format = nativeSurfaceFormat[m_format];
        data.m_mipLevel = 0;
        data.m_mipCount = 0;
        data.m_firstSlice = GetFirstSlice();
        data.m_sliceCount = 1;
        data.m_isReadOnly = true;
        m_depthStencilReadOnlyView = GetDepthStencilView(data);
    }
    return m_depthStencilReadOnlyView;
}

// 180188B30
ID3D11UnorderedAccessView* CTexture::GetUnorderedAccessView(uint32 level) {
    STextureResourceViewData data;
    data.m_format = nativeSurfaceFormat[m_format];
    data.m_mipLevel = level;
    data.m_mipCount = 0;
    data.m_firstSlice = 0;
    data.m_isReadOnly = false;
    if (m_isVolume) {
        D3D11_TEXTURE3D_DESC desc;
        GetNativeVolumeTexture()->GetDesc(&desc);
        data.m_firstSlice = GetFirstSlice();
        data.m_sliceCount = m_firstSlice == ~0u ? desc.Depth : 1;
    } else if (m_isCubeMap) {
        data.m_sliceCount = m_arraySize * 6;
    } else {
        data.m_sliceCount = m_arraySize;
    }
    return GetUnorderedAccessView(data);
}

// 18018A710
ID3D11RenderTargetView* CTexture::GetRenderTargetView() {
    if (!m_renderTargetView) {
        STextureResourceViewData data;
        data.m_format = nativeSurfaceFormat[m_format];
        data.m_mipLevel = GetFirstSlice();  // [sic]: the slice, as a mip level
        data.m_mipCount = 0;
        data.m_firstSlice = 0;
        data.m_sliceCount = 1;
        data.m_isReadOnly = false;
        m_renderTargetView = GetRenderTargetView(data);
    }
    return m_renderTargetView;
}

// 18018A780
ID3D11UnorderedAccessView* CTexture::GetUnorderedAccessView() {
    if (!m_unorderedAccessView)
        m_unorderedAccessView = GetUnorderedAccessView(0);
    return m_unorderedAccessView;
}

// 18018C770
void CTexture::Release() {
    if (__atomic_sub_fetch(&m_refcount, 1, __ATOMIC_SEQ_CST) != 0)
        return;
    if (m_nativeResource && m_isReusable) {
        AddRef();
        DestroyViews();
        CRenderDeviceD3D11::GetInstance()->AddReusableTexture(*this);
    } else {
        delete this;
    }
}

// 18018D1A0  code/platforms/xenon/graphicstoolbox/device3d/texturenative.cpp:686 on the Xbox 360
bool CTexture::AddTopMip(const void* data, unsigned int size, const void*, ColorSpace::Enum) {
    D3D11_TEXTURE2D_DESC oldDesc;
    GetNativeTexture()->GetDesc(&oldDesc);
    D3D11_TEXTURE2D_DESC desc = oldDesc;
    desc.Width = oldDesc.Width * 2;
    desc.Height = oldDesc.Height * 2;
    desc.MipLevels = oldDesc.MipLevels + 1;
    DirectX::TexMetadata metadata;
    if (DirectX::GetMetadataFromDDSMemory(data, size, 0, metadata) < 0 || metadata.width != desc.Width ||
        metadata.height != desc.Height)
        return false;

    DestroyViews();
    DirectX::TexMetadata loaded;
    DirectX::ScratchImage images;
    if (DirectX::LoadFromDDSMemory(data, size, 0, &loaded, images) < 0)
        return false;
    const DirectX::Image* image = images.GetImage(0, 0, 0);
    D3D11_TEXTURE2D_DESC reusableDesc = desc;
    reusableDesc.Format = m_nativeFormat;
    CTexture* texture = CRenderDeviceD3D11::GetInstance()->FindReusableTexture(reusableDesc);
    if (texture) {
        D3D11_TEXTURE2D_DESC stagingDesc = desc;
        stagingDesc.MipLevels = 1;
        D3D11_MAPPED_SUBRESOURCE mapped;
        ID3D11Texture2D* staging = CRenderDeviceD3D11::GetInstance()->FindStagingTexture(mapped, stagingDesc);
        if (staging) {
            CopyRows(mapped, *image);
            CRenderDeviceD3D11::GetInstance()->Unmap(staging, 0);
            CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->CopySubresourceRegion(
                texture->m_nativeResource, 0, 0, 0, 0, staging, 0, nullptr);
        } else {
            CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->UpdateSubresource(
                texture->m_nativeResource, 0, nullptr, image->pixels, image->rowPitch, image->slicePitch);
        }
        for (unsigned int i = 0; i < oldDesc.MipLevels; ++i)
            CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->CopySubresourceRegion(
                texture->m_nativeResource, i + 1, 0, 0, 0, m_nativeResource, i, nullptr);
    } else {
        ID3D11Texture2D* resource;
        if (CRenderDevice::GetInstance()->GetD3D11Device()->CreateTexture2D(&desc, nullptr, &resource) < 0)
            return false;
        CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->UpdateSubresource(
            resource, 0, nullptr, image->pixels, image->rowPitch, image->slicePitch);
        for (unsigned int i = 0; i < oldDesc.MipLevels; ++i)
            CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->CopySubresourceRegion(
                resource, i + 1, 0, 0, 0, m_nativeResource, i, nullptr);
        texture = new CTexture;
        texture->m_nativeResource = resource;
        texture->m_nativeFormat = m_nativeFormat;
        texture->m_format = m_format;
        texture->m_isReusable = true;
        texture->m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    }
    // The other texture takes the old resource, and the pool or its end with it
    ID3D11Resource* old = m_nativeResource;
    m_nativeResource = texture->m_nativeResource;
    texture->m_nativeResource = old;
    texture->Release();
    return true;
}

// 18018D850
void CTexture::Unlock(STextureLock& lock, uint32 level) {
    if (lock.m_lockSource) {
        CTexture* copy = static_cast<CTexture*>(lock.m_lockSource);
        lock.m_lockSource = nullptr;
        copy->Unlock(lock, 0);
        if (ms_renderTargetCache)
            copy->Release();
        else
            ms_renderTargetCache = copy;
        return;
    }
    const uint32 subresource = GetFirstSlice() * GetNbMips() + level;
    CRenderDeviceD3D11::GetInstance()->Unmap(GetNativeTexture(), subresource);
}
}  // namespace Device3D
