// Device3D::CTexture and CSurface over Vulkan. Only the functions that speak to the graphics API are here: the rest of
// CTexture (which view for which slice and level, references, the maps of views) stays the original's.
#include "vulkan/engine/engine.h"
#include "external/directxtex/directxtex.h"

using namespace Device3D;

// MSVC's names for enum and pointer parameters, shared by the overloads below
#define FORMAT_ENUM "W4Enum@SurfaceFormat@2@"

class CTextureVulkan : public CTexture {
public:
    void Initialize(ID3D11Texture2D* texture) FC4_VULKAN("?Initialize@CTexture@Device3D@@QEAAXPEAUID3D11Texture2D@@@Z");
    void Initialize(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format, bool useAsRenderTarget,
                    bool useAsStaging, MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality,
                    bool useAsShaderResource, int unused, unsigned int arraySize, bool useAsUnorderedAccess)
        FC4_VULKAN("?Initialize@CTexture@Device3D@@QEAAXKKK" FORMAT_ENUM "_N1W43MultiSampleType@2@I1HI1@Z");
    void Initialize(const void* data, uint32 size, uint32 pitch, uint32 width, uint32 height,
                    SurfaceFormat::Enum format, const void* header)
        FC4_VULKAN("?Initialize@CTexture@Device3D@@QEAAXPEBXKKKK" FORMAT_ENUM "0@Z");
    void Initialize(const void* data, uint32 size, const void* header, ColorSpace::Enum colorSpace, uint32 skipMips)
        FC4_VULKAN("?Initialize@CTexture@Device3D@@QEAAXPEBXK0W4Enum@ColorSpace@2@K@Z");
    void InitializeCubemapTexture(uint32 size, uint32 mipLevels, SurfaceFormat::Enum format, bool useAsRenderTarget,
                                  bool useAsUnorderedAccess)
        FC4_VULKAN("?InitializeCubemapTexture@CTexture@Device3D@@QEAAXKK" FORMAT_ENUM "_N1@Z");
    void InitializeVolumeTexture(uint32 width, uint32 height, uint32 depth, uint32 mipLevels,
                                 SurfaceFormat::Enum format, bool useAsStaging, bool useAsDynamic,
                                 bool useAsUnorderedAccess)
        FC4_VULKAN("?InitializeVolumeTexture@CTexture@Device3D@@QEAAXKKKK" FORMAT_ENUM "_N11@Z");
    void InitializeVolumeTexture(const void* const* data, uint32 size, uint32 pitch, uint32 slicePitch, uint32 width,
                                 uint32 height, uint32 depth, uint32 mipLevels, SurfaceFormat::Enum format,
                                 bool useAsUnorderedAccess)
        FC4_VULKAN("?InitializeVolumeTexture@CTexture@Device3D@@QEAAXPEBQEBXKKKKKKK" FORMAT_ENUM "_N@Z");
    void InitializeStagingTexture(CTexture* source)
        FC4_VULKAN("?InitializeStagingTexture@CTexture@Device3D@@QEAAXPEAV12@@Z");

    void GetSize(uint32& width, uint32& height) FC4_VULKAN("?GetSize@CTexture@Device3D@@QEAAXAEAK0@Z");
    void GetSize(uint32& width, uint32& height, uint32& depth) FC4_VULKAN("?GetSize@CTexture@Device3D@@QEAAXAEAK00@Z");
    int GetNbMips() FC4_VULKAN("?GetNbMips@CTexture@Device3D@@QEAAHXZ");
    bool Lock(STextureLock& lock, uint32 level, bool readOnly)
        FC4_VULKAN("?Lock@CTexture@Device3D@@QEAA_NAEAUSTextureLock@2@K_N@Z");
    void Unlock(STextureLock& lock, uint32 level) FC4_VULKAN("?Unlock@CTexture@Device3D@@QEAAXAEAUSTextureLock@2@K@Z");
    void CopyRect(CTexture* source, const STextureUpdateDesc& destDesc, const STextureUpdateDesc& sourceDesc,
                  bool useLinearFilter)
        FC4_VULKAN("?CopyRect@CTexture@Device3D@@QEAAXPEAV12@AEBUSTextureUpdateDesc@2@1_N@Z");
    void CopyRect(const STextureUpdateDesc& destDesc, const void* source, uint32 sourcePitch, uint32 sourceSlicePitch,
                  bool useLinearFilter, SurfaceFormat::Enum sourceFormat, uint32 rowPitch)
        FC4_VULKAN("?CopyRect@CTexture@Device3D@@QEAAXAEBUSTextureUpdateDesc@2@PEBXKK_N" FORMAT_ENUM "K@Z");
    void CopyBox(const void* source, ndVec_tpl<int, 3> min, ndVec_tpl<int, 3> max, uint32 rowPitch, uint32 depthPitch)
        FC4_VULKAN("?CopyBox@CTexture@Device3D@@QEAAXPEBXV?$ndVec_tpl@H$02@@1KK@Z");
    CTexture* GetTextureSlice(uint32 slice, bool copy)
        FC4_VULKAN("?GetTextureSlice@CTexture@Device3D@@QEAAPEAV12@K_N@Z");
    CTexture* GetTexture2DArrayFromCubemap()
        FC4_VULKAN("?GetTexture2DArrayFromCubemap@CTexture@Device3D@@QEAAPEAV12@XZ");
    bool AddTopMip(const void* data, unsigned int size, const void* header, ColorSpace::Enum colorSpace)
        FC4_VULKAN("?AddTopMip@CTexture@Device3D@@QEAA_NPEBXI0W4Enum@ColorSpace@2@@Z");
    bool RemoveTopMip() FC4_VULKAN("?RemoveTopMip@CTexture@Device3D@@QEAA_NXZ");

    ID3D11ShaderResourceView* GetShaderResourceView(const STextureResourceViewData& data) FC4_VULKAN(
        "?GetShaderResourceView@CTexture@Device3D@@AEAAPEAUID3D11ShaderResourceView@@AEBUSTextureResourceViewData@@@Z");
    ID3D11RenderTargetView* GetRenderTargetView(const STextureResourceViewData& data) FC4_VULKAN(
        "?GetRenderTargetView@CTexture@Device3D@@AEAAPEAUID3D11RenderTargetView@@AEBUSTextureResourceViewData@@@Z");
    ID3D11DepthStencilView* GetDepthStencilView(const STextureResourceViewData& data) FC4_VULKAN(
        "?GetDepthStencilView@CTexture@Device3D@@AEAAPEAUID3D11DepthStencilView@@AEBUSTextureResourceViewData@@@Z");
    ID3D11UnorderedAccessView* GetUnorderedAccessView(const STextureResourceViewData& data) FC4_VULKAN(
        "?GetUnorderedAccessView@CTexture@Device3D@@AEAAPEAUID3D11UnorderedAccessView@@AEBUSTextureResourceViewData@@@"
        "Z");
    ID3D11UnorderedAccessView* GetUnorderedAccessView(uint32 level)
        FC4_VULKAN("?GetUnorderedAccessView@CTexture@Device3D@@QEAAPEAUID3D11UnorderedAccessView@@K@Z");

private:
    GfxTextureObject* Object() const { return VulkanObject<GfxTextureObject>(m_nativeResource); }
    bool IsDepth(SurfaceFormat::Enum format) const {
        return format >= SurfaceFormat::D16_UNORM && format <= SurfaceFormat::D32_FLOAT_S8X24_UINT;
    }
    struct SShape {
        uint32 m_width, m_height, m_depth, m_mipLevels, m_slices, m_samples;
        bool m_isStaging, m_isDynamic;
    };
    void Make(const SShape& shape, const GfxVkPixels* pixels = nullptr);
    void Take(GfxTextureObject* texture);
};

class CSurfaceVulkan : public CSurface {
public:
    void GetSize(unsigned int& width, unsigned int& height) FC4_VULKAN("?GetSize@CSurface@Device3D@@QEAAXAEAI0@Z");
};

#define F(number) static_cast<DXGI_FORMAT>(number)
const DXGI_FORMAT s_surfaceFormats[SurfaceFormat::Count] = {
    F(87), F(87), F(87), F(91), F(91), F(91), F(88), F(88), F(93), F(28), F(29), F(31), F(30), F(32), F(71), F(71),
    F(72), F(74), F(75), F(77), F(77), F(78), F(80), F(83), F(96), F(95), F(98), F(99), F(55), F(45), F(45), F(40),
    F(20), F(61), F(63), F(61), F(62), F(65), F(65), F(54), F(56), F(41), F(41), F(42), F(42), F(49), F(49), F(49),
    F(35), F(35), F(34), F(36), F(16), F(24), F(26), F(11), F(12), F(10), F(10), F(10), F(17), F(2),  F(3),  F(0),
};
#undef F

SurfaceFormat::Enum VulkanSurfaceFormat(DXGI_FORMAT format) {
    for (int i = 0; i < SurfaceFormat::Count; ++i)
        if (s_surfaceFormats[i] == format)
            return static_cast<SurfaceFormat::Enum>(i);
    return SurfaceFormat::Unknown;
}

// The other of a pair of formats that differ in whether colours are stored sRGB-encoded, or the same.
static DXGI_FORMAT OtherEncoding(DXGI_FORMAT format) {
    static const unsigned char pairs[][2] = {{28, 29}, {71, 72}, {74, 75}, {77, 78}, {87, 91}, {88, 93}, {98, 99}};
    for (const auto& pair : pairs) {
        if (format == pair[0])
            return static_cast<DXGI_FORMAT>(pair[1]);
        if (format == pair[1])
            return static_cast<DXGI_FORMAT>(pair[0]);
    }
    return format;
}

static DXGI_FORMAT WithSRGB(DXGI_FORMAT format) {
    const DXGI_FORMAT other = OtherEncoding(format);
    return other > format ? other : format;  // in each pair the encoded one has the higher number
}

// The texture for the fields already set (format, what it is bound as, whether it is a cube or a volume).
void CTextureVulkan::Make(const SShape& shape, const GfxVkPixels* pixels) {
    GfxVkImageParms parms = {};
    const VkFormat formats[2] = {GfxVkFormat_FromDxgi(m_nativeFormat),
                                 GfxVkFormat_FromDxgi(OtherEncoding(m_nativeFormat))};
    parms.format = formats[0];
    parms.width = shape.m_width;
    parms.height = shape.m_height;
    parms.depth = shape.m_depth;
    parms.arrayLayers = shape.m_slices;
    parms.volume = m_isVolume;
    parms.cube = m_isCubeMap;
    parms.samples = static_cast<VkSampleCountFlagBits>(shape.m_samples);
    parms.mipLevels = shape.m_mipLevels;
    if (!parms.mipLevels)  // all of them
        for (uint32 size = shape.m_width | shape.m_height | shape.m_depth; size; size >>= 1)
            ++parms.mipLevels;
    parms.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (m_bindFlags & D3D11_BIND_SHADER_RESOURCE)
        parms.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (m_bindFlags & D3D11_BIND_RENDER_TARGET)
        parms.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (m_bindFlags & D3D11_BIND_DEPTH_STENCIL)
        parms.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (m_bindFlags & D3D11_BIND_UNORDERED_ACCESS)
        parms.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    if (formats[1] != formats[0]) {
        parms.mutableFormat = true;
        parms.viewFormats = formats;
        parms.viewFormatCount = 2;
    }
    GfxTextureObject* texture = nullptr;
    if (parms.format == VK_FORMAT_UNDEFINED)
        GfxVk_SetError("a texture in a format Vulkan doesn't have", m_nativeFormat);
    else if (shape.m_isStaging)
        texture = GfxTextureObject_CreateStaging(&parms);
    else
        texture = GfxTextureObject_Create(&parms, pixels);
    if (texture && shape.m_isDynamic && !GfxTextureObject_KeepBits(texture)) {
        GfxObject_Release(texture);
        texture = nullptr;
    }
    if (!texture)
        VulkanLogError("a texture");
    m_nativeResource = EngineObject<ID3D11Resource>(texture);
}

// 18017ADA0
void CTextureVulkan::Initialize(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format,
                                bool useAsRenderTarget, bool useAsStaging, MultiSampleType::Enum multiSampleType,
                                unsigned int, bool useAsShaderResource, int, unsigned int arraySize,
                                bool useAsUnorderedAccess) {
    m_bindFlags = !useAsStaging && useAsShaderResource ? D3D11_BIND_SHADER_RESOURCE : 0;
    if (IsDepth(format))
        m_bindFlags |= D3D11_BIND_DEPTH_STENCIL;
    else if (useAsRenderTarget)
        m_bindFlags |= D3D11_BIND_RENDER_TARGET;
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;
    m_multiSampleType = multiSampleType;
    m_multiSampleQuality = 0;
    m_isMultiSampled = multiSampleType != MultiSampleType::None;
    m_format = format;
    m_nativeFormat = s_surfaceFormats[format];
    m_arraySize = arraySize;
    // 2, 4, 8 and 16 samples are numbered 2 to 5
    const uint32 samples = multiSampleType >= MultiSampleType::Samples2 ? 1u << (multiSampleType - 1) : 1;
    Make({width, height, 1, mipLevels, arraySize, samples, useAsStaging, false});
}

// 18017ACD0
void CTextureVulkan::Initialize(const void* data, uint32, uint32 pitch, uint32 width, uint32 height,
                                SurfaceFormat::Enum format, const void*) {
    m_format = format;
    m_nativeFormat = s_surfaceFormats[format];
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    const GfxVkPixels pixels = {data, pitch, 0};
    Make({width, height, 1, 1, 1, 1, false, false}, &pixels);
}

// 18017DDB0  From a DDS file. The first `skipMips` levels are left out, but never the last three.
void CTextureVulkan::Initialize(const void* data, uint32 size, const void*, ColorSpace::Enum colorSpace,
                                uint32 skipMips) {
    DirectX::TexMetadata metadata;
    DirectX::ScratchImage images;
    if (DirectX::LoadFromDDSMemory(data, size, 0, &metadata, images) < 0)
        return;
    m_nativeFormat = colorSpace == ColorSpace::sRGB ? WithSRGB(metadata.format) : metadata.format;
    m_format = VulkanSurfaceFormat(m_nativeFormat);
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    m_isCubeMap = (metadata.miscFlags & DirectX::TEX_MISC_TEXTURECUBE) != 0;
    m_isVolume = metadata.dimension == DirectX::TEX_DIMENSION_TEXTURE3D;
    const uint32 faces = m_isCubeMap ? 6 : 1, slices = static_cast<uint32>(metadata.arraySize);
    if (slices > faces)
        m_arraySize = slices / faces;
    // (The original marks plain textures for its pool of used ones, which is for Direct3D's slow creation.)

    uint32 skipped = 0;
    if (slices == 1 && !m_isVolume && metadata.mipLevels > 3)
        skipped = skipMips < metadata.mipLevels - 3 ? skipMips : static_cast<uint32>(metadata.mipLevels - 3);
    const uint32 levels = static_cast<uint32>(metadata.mipLevels) - skipped;
    GfxVkPixels* pixels = static_cast<GfxVkPixels*>(GfxVkPlatform_Alloc(sizeof(GfxVkPixels) * levels * slices));
    if (!pixels)
        return;
    for (uint32 slice = 0; slice < slices; ++slice) {
        for (uint32 level = 0; level < levels; ++level) {
            const DirectX::Image* image = images.GetImage(level + skipped, slice, 0);  // a volume's others follow it
            if (image)
                pixels[slice * levels + level] = {image->pixels, static_cast<uint32>(image->rowPitch),
                                                  static_cast<uint32>(image->slicePitch)};
        }
    }
    const DirectX::Image* first = images.GetImage(skipped, 0, 0);
    if (first)
        Make({static_cast<uint32>(first->width), static_cast<uint32>(first->height),
              m_isVolume ? static_cast<uint32>(metadata.depth) : 1, levels, slices, 1, false, false},
             pixels);
    GfxVkPlatform_Free(pixels);
}

// 18017AF60
void CTextureVulkan::InitializeCubemapTexture(uint32 size, uint32 mipLevels, SurfaceFormat::Enum format,
                                              bool useAsRenderTarget, bool useAsUnorderedAccess) {
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (IsDepth(format))
        m_bindFlags |= D3D11_BIND_DEPTH_STENCIL;
    else if (useAsRenderTarget)
        m_bindFlags |= D3D11_BIND_RENDER_TARGET;
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;
    m_format = format;
    m_nativeFormat = s_surfaceFormats[format];
    m_isCubeMap = true;
    Make({size, size, 1, mipLevels, 6, 1, false, false});
    if (!m_nativeResource)
        m_isCubeMap = false;
}

// 18017B070
void CTextureVulkan::InitializeVolumeTexture(uint32 width, uint32 height, uint32 depth, uint32 mipLevels,
                                             SurfaceFormat::Enum format, bool useAsStaging, bool useAsDynamic,
                                             bool useAsUnorderedAccess) {
    m_format = format;
    m_nativeFormat = s_surfaceFormats[format];
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;
    m_isVolume = true;
    Make({width, height, depth, mipLevels, 1, 1, useAsStaging, useAsDynamic});
    if (!m_nativeResource)
        m_isVolume = false;
}

// 18017B180  `pitch` is of the first level's rows, and those of the others follow from their widths.
void CTextureVulkan::InitializeVolumeTexture(const void* const* data, uint32, uint32 pitch, uint32, uint32 width,
                                             uint32 height, uint32 depth, uint32 mipLevels, SurfaceFormat::Enum format,
                                             bool useAsUnorderedAccess) {
    m_format = format;
    m_nativeFormat = s_surfaceFormats[format];
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    m_isVolume = true;
    GfxVkPixels pixels[16];
    const uint32 texel = pitch / width;
    for (uint32 i = 0, w = width, h = height; i < mipLevels && i < 16; ++i) {
        pixels[i] = {data[i], w * texel, w * h * texel};
        w = w > 1 ? w >> 1 : 1;
        h = h > 1 ? h >> 1 : 1;
    }
    if (useAsUnorderedAccess)
        m_bindFlags |= D3D11_BIND_UNORDERED_ACCESS;
    Make({width, height, depth, mipLevels, 1, 1, false, false}, pixels);
    m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (!m_nativeResource)
        m_isVolume = false;
}

// 18017DF90  For the CPU to read the source through: one slice of it, or of a volume, its size and levels.
void CTextureVulkan::InitializeStagingTexture(CTexture* source) {
    const GfxTextureObject* from = VulkanObject<GfxTextureObject>(source->m_nativeResource);
    m_nativeResource = nullptr;
    unk_34 = true;
    if (!from)
        return;
    m_format = VulkanSurfaceFormat(source->m_nativeFormat);
    m_bindFlags = IsDepth(m_format) ? D3D11_BIND_DEPTH_STENCIL : 0;
    m_multiSampleType = MultiSampleType::None;
    m_multiSampleQuality = 0;
    m_isMultiSampled = false;
    m_nativeFormat = s_surfaceFormats[m_format];
    m_arraySize = 1;
    const GfxVkImage& image = from->image;
    Make({image.extent.width, image.extent.height, 1, image.mipLevels, 1, 1, true, false});
}

// 18017B2F0
void CTextureVulkan::Initialize(ID3D11Texture2D* native) {
    GfxTextureObject* texture = VulkanObject<GfxTextureObject>(native);
    if (!texture)
        return;
    GfxObject_AddRef(texture);
    m_nativeResource = native;
    VULKAN_NOT_YET("CTexture::Initialize(texture): its format isn't known");
}

// 18017B4B0
void CTextureVulkan::GetSize(uint32& width, uint32& height) {
    const GfxTextureObject* texture = Object();
    width = texture ? texture->image.extent.width : 0;
    height = texture ? texture->image.extent.height : 0;
}

// 18017B4F0
void CTextureVulkan::GetSize(uint32& width, uint32& height, uint32& depth) {
    const GfxTextureObject* texture = Object();
    GetSize(width, height);
    depth = !texture ? 0 : m_isVolume ? texture->image.extent.depth : texture->image.arrayLayers;
}

// 18017DD70
void CSurfaceVulkan::GetSize(unsigned int& width, unsigned int& height) {
    const GfxTextureObject* texture = VulkanObject<GfxTextureObject>(m_texture->m_nativeResource);
    width = texture ? texture->image.extent.width : 0;
    height = texture ? texture->image.extent.height : 0;
}

// 18017B740
int CTextureVulkan::GetNbMips() {
    const GfxTextureObject* texture = Object();
    return texture ? texture->image.mipLevels : 0;
}

// 18017B380  A staging texture's own memory, after the GPU's copies; a dynamic one's copy, whose old contents are gone.
bool CTextureVulkan::Lock(STextureLock& lock, uint32 level, bool readOnly) {
    lock.m_bits = nullptr;
    GfxTextureObject* texture = Object();
    if (!texture || !texture->bits)
        return false;
    if (texture->memory.buffer)
        VulkanWait(texture->point);
    const GfxTexturePlace place = GfxTextureObject_Place(texture, level, GetFirstSlice());
    lock.m_lockSource = nullptr;
    lock.m_readOnly = readOnly;
    lock.m_bits = texture->bits + place.offset;
    lock.m_depth = 0;
    lock.m_pitch = place.rowPitch;
    lock.m_slicePitch = m_isVolume ? place.slicePitch : 0;
    lock.m_width = texture->image.extent.width;
    lock.m_height = texture->image.extent.height;
    return true;
}

// 18018D850
void CTextureVulkan::Unlock(STextureLock& lock, uint32 level) {
    GfxTextureObject* texture = Object();
    if (!texture || !texture->bits || texture->memory.buffer || lock.m_readOnly)
        return;
    const uint32 slice = GetFirstSlice();
    const GfxTexturePlace place = GfxTextureObject_Place(texture, level, slice);
    VulkanWriteTexture(texture, level, slice, nullptr, texture->bits + place.offset, place.rowPitch, place.slicePitch);
}

// ---- copies ----
static VkExtent3D BoxExtent(const GfxVkImage& image, uint32 level, const VulkanBox*& box, VulkanBox& whole) {
    const VkExtent3D extent = GfxVkImage_LevelExtent(&image, level);
    if (!box) {
        whole = {0, 0, 0, extent.width, extent.height, extent.depth};
        box = &whole;
    }
    // Direct3D drops what lies outside
    const uint32 right = box->right < extent.width ? box->right : extent.width,
                 bottom = box->bottom < extent.height ? box->bottom : extent.height,
                 back = box->back < extent.depth ? box->back : extent.depth;
    return {right > box->left ? right - box->left : 0, bottom > box->top ? bottom - box->top : 0,
            back > box->front ? back - box->front : 0};
}

static VkImageSubresourceLayers Layers(const GfxVkImage& image, uint32 level, uint32 slice) {
    // a buffer takes one aspect at a time: depth
    const VkImageAspectFlags aspect =
        image.aspect & VK_IMAGE_ASPECT_DEPTH_BIT ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    return {aspect, level, slice, 1};
}

// Where a box is in a staging texture, for a copy between it and an image.
static VkBufferImageCopy InMemory(const GfxTextureObject* texture, uint32 level, uint32 slice, uint32 x, uint32 y,
                                  uint32 z) {
    const GfxTexturePlace place = GfxTextureObject_Place(texture, level, slice);
    GfxVkFormatBlock block = GfxVkFormat_Block(texture->image.format);
    if (!block.bytes)
        block = {4, 1, 1};
    VkBufferImageCopy part = {};
    part.bufferOffset = place.offset + z * static_cast<uint64>(place.slicePitch) +
                        y / block.height * static_cast<uint64>(place.rowPitch) + x / block.width * block.bytes;
    part.bufferRowLength = place.rowPitch / block.bytes * block.width;
    part.bufferImageHeight = place.slicePitch / place.rowPitch * block.height;
    return part;
}

void VulkanCopyTexture(GfxTextureObject* to, uint32 toLevel, uint32 toSlice, uint32 x, uint32 y, uint32 z,
                       GfxTextureObject* from, uint32 fromLevel, uint32 fromSlice, const VulkanBox* box) {
    if (!to || !from || fromLevel >= from->image.mipLevels || toLevel >= to->image.mipLevels ||
        fromSlice >= from->image.arrayLayers || toSlice >= to->image.arrayLayers)
        return;
    VulkanBox whole;
    VkExtent3D extent = BoxExtent(from->image, fromLevel, box, whole);
    const VkExtent3D room = GfxVkImage_LevelExtent(&to->image, toLevel);
    if (x >= room.width || y >= room.height || z >= room.depth)
        return;
    // Small levels of compressed formats are as large as their texels here and as their blocks in Direct3D
    extent.width = extent.width < room.width - x ? extent.width : room.width - x;
    extent.height = extent.height < room.height - y ? extent.height : room.height - y;
    extent.depth = extent.depth < room.depth - z ? extent.depth : room.depth - z;
    if (!extent.width || !extent.height || !extent.depth)
        return;
    const VkOffset3D source = {static_cast<int>(box->left), static_cast<int>(box->top), static_cast<int>(box->front)},
                     dest = {static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)};
    if (to->image.image && from->image.image) {
        VkImageCopy part = {};
        part.srcSubresource = {from->image.aspect, fromLevel, fromSlice, 1};
        part.dstSubresource = {to->image.aspect, toLevel, toSlice, 1};
        part.srcOffset = source;
        part.dstOffset = dest;
        part.extent = extent;
        g_vulkan->device.CopyParts(&to->image, &from->image, 1, &part);
    } else if (from->image.image) {
        VkBufferImageCopy part = InMemory(to, toLevel, toSlice, x, y, z);
        part.imageSubresource = Layers(from->image, fromLevel, fromSlice);
        part.imageOffset = source;
        part.imageExtent = extent;
        g_vulkan->device.ReadImage(&from->image, to->memory.buffer, 1, &part);
        to->point = GfxVk_Point();
    } else if (to->image.image) {
        VkBufferImageCopy part = InMemory(from, fromLevel, fromSlice, box->left, box->top, box->front);
        part.imageSubresource = Layers(to->image, toLevel, toSlice);
        part.imageOffset = dest;
        part.imageExtent = extent;
        g_vulkan->device.WriteImage(&to->image, from->memory.buffer, 1, &part);
        from->point = GfxVk_Point();
    } else {
        VULKAN_NOT_YET("a copy from one staging texture to another");
    }
}

void VulkanWriteTexture(GfxTextureObject* to, uint32 level, uint32 slice, const VulkanBox* box, const void* data,
                        uint32 rowPitch, uint32 slicePitch) {
    if (!to || !to->image.image || level >= to->image.mipLevels || slice >= to->image.arrayLayers)
        return;
    VulkanBox whole;
    const VkExtent3D extent = BoxExtent(to->image, level, box, whole);
    const GfxVkFormatBlock block = GfxVkFormat_Block(to->image.format);
    if (!block.bytes || !extent.width || !extent.height || !extent.depth)
        return;
    const uint32 rowSize = (extent.width + block.width - 1) / block.width * block.bytes,
                 rows = (extent.height + block.height - 1) / block.height;
    GfxVkUpload upload;
    if (!GfxVkUpload_Alloc(static_cast<uint64>(rowSize) * rows * extent.depth, 16, &upload))
        return VulkanLogError("a texture's new contents");
    unsigned char* out = static_cast<unsigned char*>(upload.data);
    for (uint32 z = 0; z < extent.depth; ++z)
        for (uint32 row = 0; row < rows; ++row, out += rowSize)
            memcpy(out,
                   static_cast<const unsigned char*>(data) + z * static_cast<uint64>(slicePitch) +
                       row * static_cast<uint64>(rowPitch),
                   rowSize);
    VkBufferImageCopy part = {};
    part.bufferOffset = upload.offset;
    part.imageSubresource = Layers(to->image, level, slice);
    part.imageOffset = {static_cast<int>(box->left), static_cast<int>(box->top), static_cast<int>(box->front)};
    part.imageExtent = extent;
    g_vulkan->device.WriteImage(&to->image, upload.buffer, 1, &part);
}

// 18017B5A0, and CRenderDeviceD3D11::Update (180179B90) behind it
void CTextureVulkan::CopyRect(CTexture* source, const STextureUpdateDesc& destDesc,
                              const STextureUpdateDesc& sourceDesc, bool) {
    if (!destDesc.m_useMipLevel && !sourceDesc.m_useMipLevel)
        return CRenderDevice::GetInstance()->CopyResource(this, source);
    const VulkanBox box = {sourceDesc.m_rectLeft,  sourceDesc.m_rectTop,    0,
                           sourceDesc.m_rectRight, sourceDesc.m_rectBottom, 1};
    VulkanCopyTexture(Object(), destDesc.m_useMipLevel ? destDesc.m_mipLevel : 0, m_isCubeMap ? destDesc.m_cubeFace : 0,
                      destDesc.m_useRect ? destDesc.m_rectLeft : 0, destDesc.m_useRect ? destDesc.m_rectTop : 0, 0,
                      VulkanObject<GfxTextureObject>(source->m_nativeResource),
                      sourceDesc.m_useMipLevel ? sourceDesc.m_mipLevel : 0,
                      source->m_isCubeMap ? sourceDesc.m_cubeFace : 0, sourceDesc.m_useRect ? &box : nullptr);
}

// 18017B660
void CTextureVulkan::CopyRect(const STextureUpdateDesc& destDesc, const void* source, uint32, uint32, bool,
                              SurfaceFormat::Enum, uint32 rowPitch) {
    const VulkanBox box = {destDesc.m_rectLeft, destDesc.m_rectTop, 0, destDesc.m_rectRight, destDesc.m_rectBottom, 1};
    VulkanWriteTexture(Object(), destDesc.m_useMipLevel ? destDesc.m_mipLevel : 0, GetFirstSlice(),
                       destDesc.m_useRect ? &box : nullptr, source, rowPitch, 0);
}

// 180180FD0
void CTextureVulkan::CopyBox(const void* source, ndVec_tpl<int, 3> min, ndVec_tpl<int, 3> max, uint32 rowPitch,
                             uint32 depthPitch) {
    const VulkanBox box = {static_cast<uint32>(min.x), static_cast<uint32>(min.y), static_cast<uint32>(min.z),
                           static_cast<uint32>(max.x), static_cast<uint32>(max.y), static_cast<uint32>(max.z)};
    VulkanWriteTexture(Object(), 0, 0, &box, source, rowPitch, depthPitch);
}

// 1801868C0
CTexture* CTextureVulkan::GetTextureSlice(uint32 slice, bool copy) {
    GfxTextureObject* from = Object();
    CTextureVulkan* texture = static_cast<CTextureVulkan*>(new CTexture);
    if (copy) {
        texture->m_format = VulkanSurfaceFormat(m_nativeFormat);
        texture->m_nativeFormat = s_surfaceFormats[texture->m_format];
        texture->m_bindFlags = D3D11_BIND_SHADER_RESOURCE | (IsDepth(texture->m_format) ? D3D11_BIND_DEPTH_STENCIL : 0);
        if (from) {
            const GfxVkImage& image = from->image;
            texture->Make({image.extent.width, image.extent.height, 1, image.mipLevels, 1, 1, false, false});
            VulkanCopyTexture(texture->Object(), 0, 0, 0, 0, 0, from, 0, slice, nullptr);  // the first level only
        }
        return texture;
    }
    GfxObject_AddRef(from);
    texture->m_nativeResource = m_nativeResource;
    texture->m_firstSlice = slice;
    texture->m_arraySize = m_arraySize;
    texture->m_isCubeMap = m_isCubeMap;
    texture->m_isVolume = m_isVolume;
    texture->m_isMultiSampled = m_isMultiSampled;
    texture->m_nativeFormat = m_nativeFormat;
    texture->m_format = m_format;
    texture->m_bindFlags = m_bindFlags;
    return texture;
}

// 180186AD0
CTexture* CTextureVulkan::GetTexture2DArrayFromCubemap() {
    CTexture* texture = new CTexture;
    GfxObject_AddRef(Object());
    texture->m_nativeResource = m_nativeResource;
    texture->m_arraySize = m_arraySize * 6;
    texture->m_isVolume = m_isVolume;
    texture->m_isMultiSampled = m_isMultiSampled;
    texture->m_nativeFormat = m_nativeFormat;
    texture->m_format = m_format;
    texture->m_bindFlags = m_bindFlags;
    return texture;
}

// ---- streaming ----
void DestroyViews(CTexture* texture) __asm__(
    "?DestroyViews@CTexture@Device3D@@AEAAXXZ");  // 1801810B0, a private member

void CTextureVulkan::Take(GfxTextureObject* texture) {
    GfxObject_Release(Object());
    m_nativeResource = EngineObject<ID3D11Resource>(texture);
}

// 18018D1A0
bool CTextureVulkan::AddTopMip(const void* data, unsigned int size, const void*, ColorSpace::Enum) {
    GfxTextureObject* old = Object();
    DirectX::TexMetadata metadata;
    if (!old || DirectX::GetMetadataFromDDSMemory(data, size, 0, metadata) < 0 ||
        metadata.width != old->image.extent.width * 2 || metadata.height != old->image.extent.height * 2)
        return false;
    DirectX::ScratchImage images;
    if (DirectX::LoadFromDDSMemory(data, size, 0, &metadata, images) < 0)
        return false;
    const DirectX::Image* image = images.GetImage(0, 0, 0);
    if (!image)
        return false;
    CTextureVulkan larger;  // for what it is made as
    larger.m_nativeFormat = m_nativeFormat;
    larger.m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    larger.Make({static_cast<uint32>(metadata.width), static_cast<uint32>(metadata.height), 1, old->image.mipLevels + 1,
                 1, 1, false, false});
    GfxTextureObject* made = larger.Object();
    if (!made)
        return false;
    larger.m_nativeResource = nullptr;
    VulkanWriteTexture(made, 0, 0, nullptr, image->pixels, static_cast<uint32>(image->rowPitch),
                       static_cast<uint32>(image->slicePitch));
    g_vulkan->device.CopyLevels(&made->image, 1, &old->image, 0, old->image.mipLevels);
    ::DestroyViews(this);
    Take(made);
    return true;
}

// 18018D630
bool CTextureVulkan::RemoveTopMip() {
    GfxTextureObject* old = Object();
    if (!old)
        return false;
    const VkExtent3D& extent = old->image.extent;
    if (old->image.mipLevels == 1 || extent.width < 9 || extent.height < 9 ||
        (extent.width < 0x41 && extent.height < 0x41))
        return false;
    CTextureVulkan smaller;
    smaller.m_nativeFormat = m_nativeFormat;
    smaller.m_bindFlags = D3D11_BIND_SHADER_RESOURCE;
    smaller.Make(
        {extent.width / 2, extent.height / 2, 1, old->image.mipLevels - 1, old->image.arrayLayers, 1, false, false});
    GfxTextureObject* made = smaller.Object();
    if (!made)
        return false;
    smaller.m_nativeResource = nullptr;
    g_vulkan->device.CopyLevels(&made->image, 0, &old->image, 1, old->image.mipLevels - 1);
    ::DestroyViews(this);
    Take(made);
    return true;
}

// ---- views ----
template <class Views>
static __forceinline auto* Known(Views& views, uint32 key) {
    auto i = views.Find(key);
    return i != views.End() ? &i->second : nullptr;
}

// 180186B50
ID3D11ShaderResourceView* CTextureVulkan::GetShaderResourceView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11ShaderResourceView** known = Known(m_shaderResourceViews, key))
        return *known;
    GfxTextureObject* texture = Object();
    GfxViewObject* view = nullptr;
    if (texture && texture->image.image && data.m_mipLevel < texture->image.mipLevels) {
        const GfxVkImage& image = texture->image;
        // What Direct3D makes of a view follows from the resource: only one of several slices is an array
        const bool isArray = !m_isVolume && image.arrayLayers > 1;
        VkImageViewType type = m_isVolume                             ? VK_IMAGE_VIEW_TYPE_3D
                               : m_isCubeMap && image.arrayLayers > 6 ? VK_IMAGE_VIEW_TYPE_CUBE_ARRAY
                               : m_isCubeMap                          ? VK_IMAGE_VIEW_TYPE_CUBE
                               : isArray                              ? VK_IMAGE_VIEW_TYPE_2D_ARRAY
                                                                      : VK_IMAGE_VIEW_TYPE_2D;
        uint32 firstSlice = isArray ? data.m_firstSlice : 0, sliceCount = isArray ? data.m_sliceCount : 1;
        if (type == VK_IMAGE_VIEW_TYPE_CUBE)
            firstSlice = 0, sliceCount = 6;
        else if (type == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY)
            firstSlice = data.m_firstSlice, sliceCount = data.m_sliceCount * 6;
        const uint32 levels = image.mipLevels - data.m_mipLevel;
        const VkFormat format =
            image.aspect & VK_IMAGE_ASPECT_DEPTH_BIT ? image.format : GfxVkFormat_FromDxgi(data.m_format);
        view = GfxViewObject_CreateImage(
            texture, format, type, GfxVkFormat_ReadAspect(&image, data.m_format), data.m_mipLevel,
            data.m_mipCount && data.m_mipCount < levels ? data.m_mipCount : levels, firstSlice, sliceCount,
            VK_IMAGE_USAGE_SAMPLED_BIT, GfxVkFormat_Components(data.m_format));
        if (!view)
            VulkanLogError("a view for shaders");
    }
    m_shaderResourceViews[key] = EngineObject<ID3D11ShaderResourceView>(view);
    return EngineObject<ID3D11ShaderResourceView>(view);
}

// 180186CF0
ID3D11RenderTargetView* CTextureVulkan::GetRenderTargetView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11RenderTargetView** known = Known(m_renderTargetViews, key))
        return *known;
    GfxTextureObject* texture = Object();
    GfxTargetObject* view = nullptr;
    if (m_isVolume)
        VULKAN_NOT_YET("drawing to a volume texture");
    else if (texture && texture->image.image && data.m_mipLevel < texture->image.mipLevels) {
        const bool isArray = texture->image.arrayLayers > 1;
        view = GfxTargetObject_Create(texture, GfxVkFormat_FromDxgi(data.m_format), data.m_mipLevel,
                                      isArray ? data.m_firstSlice : 0, isArray ? data.m_sliceCount : 1);
        if (!view)
            VulkanLogError("a render target's view");
    }
    m_renderTargetViews[key] = EngineObject<ID3D11RenderTargetView>(view);
    return EngineObject<ID3D11RenderTargetView>(view);
}

// 180186EC0
ID3D11DepthStencilView* CTextureVulkan::GetDepthStencilView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11DepthStencilView** known = Known(m_depthStencilViews, key))
        return *known;
    GfxTextureObject* texture = Object();
    GfxTargetObject* view = nullptr;
    if (texture && texture->image.image && data.m_mipLevel < texture->image.mipLevels) {
        const bool isArray = texture->image.arrayLayers > 1;
        view = GfxTargetObject_Create(texture, texture->image.format, data.m_mipLevel, isArray ? data.m_firstSlice : 0,
                                      isArray ? data.m_sliceCount : 1, data.m_isReadOnly);
        if (!view)
            VulkanLogError("a depth-stencil view");
    }
    m_depthStencilViews[key] = EngineObject<ID3D11DepthStencilView>(view);
    return EngineObject<ID3D11DepthStencilView>(view);
}

// 180187060
ID3D11UnorderedAccessView* CTextureVulkan::GetUnorderedAccessView(const STextureResourceViewData& data) {
    const uint32 key = data.GetKey();
    if (ID3D11UnorderedAccessView** known = Known(m_unorderedAccessViews, key))
        return *known;
    GfxTextureObject* texture = Object();
    GfxViewObject* view = nullptr;
    if (texture && texture->image.image && data.m_mipLevel < texture->image.mipLevels) {
        const bool isArray = !m_isVolume && texture->image.arrayLayers > 1;
        const VkImageViewType type = m_isVolume ? VK_IMAGE_VIEW_TYPE_3D
                                     : isArray  ? VK_IMAGE_VIEW_TYPE_2D_ARRAY
                                                : VK_IMAGE_VIEW_TYPE_2D;
        view = GfxViewObject_CreateImage(texture, GfxVkFormat_FromDxgi(data.m_format), type, VK_IMAGE_ASPECT_COLOR_BIT,
                                         data.m_mipLevel, 1, isArray ? data.m_firstSlice : 0,
                                         isArray ? data.m_sliceCount : 1, VK_IMAGE_USAGE_STORAGE_BIT);
        if (!view)
            VulkanLogError("a read-write view");
    }
    m_unorderedAccessViews[key] = EngineObject<ID3D11UnorderedAccessView>(view);
    return EngineObject<ID3D11UnorderedAccessView>(view);
}

// 180188B30
ID3D11UnorderedAccessView* CTextureVulkan::GetUnorderedAccessView(uint32 level) {
    STextureResourceViewData data;
    data.m_format = s_surfaceFormats[m_format];
    data.m_mipLevel = level;
    data.m_mipCount = 0;
    data.m_firstSlice = 0;
    data.m_isReadOnly = false;
    data.m_sliceCount = m_isCubeMap ? m_arraySize * 6 : m_arraySize;
    if (m_isVolume) {
        const GfxTextureObject* texture = Object();
        data.m_firstSlice = GetFirstSlice();
        data.m_sliceCount = m_firstSlice == ~0u && texture ? texture->image.extent.depth : 1;
    }
    return GetUnorderedAccessView(data);
}
