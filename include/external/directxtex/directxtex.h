// DirectXTex, as linked into the game (a 2012 version): what the reconstruction calls. Microsoft's names.
#pragma once
#include "external/d3d11/d3d11.h"

namespace DirectX {
enum TEX_MISC_FLAG { TEX_MISC_TEXTURECUBE = 0x4 };
enum TEX_DIMENSION { TEX_DIMENSION_TEXTURE1D = 2, TEX_DIMENSION_TEXTURE2D = 3, TEX_DIMENSION_TEXTURE3D = 4 };

struct TexMetadata {
    uint64 width, height, depth, arraySize, mipLevels;
    uint32 miscFlags;
    DXGI_FORMAT format;
    TEX_DIMENSION dimension;
};
FC4_SIZE(TexMetadata, 0x38);

struct Image {
    uint64 width, height;
    DXGI_FORMAT format;
    uint64 rowPitch, slicePitch;
    unsigned char* pixels;
};
FC4_SIZE(Image, 0x30);

class ScratchImage {
public:
    __forceinline ScratchImage() : m_nimages(0), m_size(0), m_image(nullptr), m_memory(nullptr) {}
    __forceinline ~ScratchImage() { Release(); }

    void Release();
    bool OverrideFormat(DXGI_FORMAT f);
    const Image* GetImage(uint64 mip, uint64 item, uint64 slice) const;

private:
    uint64 m_nimages;
    uint64 m_size;
    TexMetadata m_metadata;
    Image* m_image;
    unsigned char* m_memory;
};
FC4_SIZE(ScratchImage, 0x58);

HRESULT GetMetadataFromDDSMemory(const void* source, uint64 size, unsigned long flags, TexMetadata& metadata);
HRESULT LoadFromDDSMemory(const void* source, uint64 size, unsigned long flags, TexMetadata* metadata, ScratchImage& image);
DXGI_FORMAT MakeTypeless(DXGI_FORMAT format);
}  // namespace DirectX
