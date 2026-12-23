#include "code/graphicstoolbox/device3d/device3denum.h"

namespace Device3D {
// 1801201B0  code/graphicstoolbox/device3d/device3denum.cpp (line not known)
unsigned int GetSurfaceFormatBPP(SurfaceFormat::Enum format) {
    switch (format) {
    case SurfaceFormat::B8G8R8A8_UNORM:
    case SurfaceFormat::B8G8R8A8_UNORM_LINEAR:
    case SurfaceFormat::B8G8R8A8_UNORM_LINEAR_NOTTYPELESS:
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB:
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR:
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS:
    case SurfaceFormat::B8G8R8X8_UNORM:
    case SurfaceFormat::B8G8R8X8_UNORM_LINEAR:
    case SurfaceFormat::B8G8R8X8_UNORM_SRGB:
    case SurfaceFormat::R8G8B8A8_UNORM:
    case SurfaceFormat::R8G8B8A8_UNORM_SRGB:
    case SurfaceFormat::R8G8B8A8_SNORM:
    case SurfaceFormat::R8G8B8A8_UINT:
    case SurfaceFormat::R8G8B8A8_SINT:
    case SurfaceFormat::D24_UNORM_S8_UINT:
    case SurfaceFormat::D24_FLOAT_S8_UINT:
    case SurfaceFormat::D32_FLOAT:
    case SurfaceFormat::R32_FLOAT:
    case SurfaceFormat::R32_FLOAT_LINEAR:
    case SurfaceFormat::R32_UINT:
    case SurfaceFormat::R32_UINT_LINEAR:
    case SurfaceFormat::R16G16_UNORM:
    case SurfaceFormat::R16G16_UNORM_LINEAR:
    case SurfaceFormat::R16G16_FLOAT:
    case SurfaceFormat::R16G16_UINT:
    case SurfaceFormat::R10G10B10A2_UNORM:
    case SurfaceFormat::R11G11B10_FLOAT:
        return 32;
    case SurfaceFormat::BC1_UNORM:
    case SurfaceFormat::BC1_UNORM_LINEAR:
    case SurfaceFormat::BC1_UNORM_SRGB:
    case SurfaceFormat::BC4_UNORM:
        return 4;
    case SurfaceFormat::BC2_UNORM:
    case SurfaceFormat::BC2_UNORM_SRGB:
    case SurfaceFormat::BC3_UNORM:
    case SurfaceFormat::BC3_UNORM_LINEAR:
    case SurfaceFormat::BC3_UNORM_SRGB:
    case SurfaceFormat::BC5_UNORM:
    case SurfaceFormat::R8_UNORM:
    case SurfaceFormat::R8_SNORM:
    case SurfaceFormat::R8_UNORM_LINEAR:
    case SurfaceFormat::R8_UINT:
    case SurfaceFormat::A8_UNORM:
    case SurfaceFormat::A8_UNORM_LINEAR:
        return 8;
    case SurfaceFormat::BC6H_SF16:
    case SurfaceFormat::BC6H_UF16:
    case SurfaceFormat::BC7_UNORM:
    case SurfaceFormat::BC7_UNORM_SRGB:
    case SurfaceFormat::D16_UNORM:
    case SurfaceFormat::R16_FLOAT:
    case SurfaceFormat::R16_UNORM:
    case SurfaceFormat::A8L8_UNORM_LINEAR:
    case SurfaceFormat::R8G8_UNORM:
    case SurfaceFormat::R8G8_UNORM_LINEAR:
        return 16;
    case SurfaceFormat::D32_FLOAT_S8X24_UINT:
    case SurfaceFormat::R32G32_FLOAT:
    case SurfaceFormat::R16G16B16A16_UNORM:
    case SurfaceFormat::R16G16B16A16_UINT:
    case SurfaceFormat::R16G16B16A16_FLOAT:
    case SurfaceFormat::R16G16B16A16_FLOAT_LINEAR:
    case SurfaceFormat::R16G16B16A16_FLOAT_64:
    case SurfaceFormat::R32G32_UINT:
        return 64;
    case SurfaceFormat::R32G32B32A32_FLOAT:
    case SurfaceFormat::R32G32B32A32_UINT:
        return 128;
    default:
        return 1024;
    }
}

// 180120300  code/graphicstoolbox/device3d/device3denum.cpp (line not known)
bool GetIsSurfaceSRGB(SurfaceFormat::Enum format) {
    switch (format) {
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB:
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR:
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS:
    case SurfaceFormat::B8G8R8X8_UNORM_SRGB:
    case SurfaceFormat::R8G8B8A8_UNORM_SRGB:
    case SurfaceFormat::BC1_UNORM_SRGB:
    case SurfaceFormat::BC2_UNORM_SRGB:
    case SurfaceFormat::BC3_UNORM_SRGB:
    case SurfaceFormat::BC7_UNORM_SRGB:
        return true;
    default:
        return false;
    }
}

// 180120430  code/graphicstoolbox/device3d/device3denum.cpp:41
const char* GetTextureFormatName(SurfaceFormat::Enum format) {
    switch (format) {
    case SurfaceFormat::B8G8R8A8_UNORM:
        return "B8G8R8A8_UNORM";
    case SurfaceFormat::B8G8R8A8_UNORM_LINEAR:
        return "B8G8R8A8_UNORM_LINEAR";
    case SurfaceFormat::B8G8R8A8_UNORM_LINEAR_NOTTYPELESS:
        return "B8G8R8A8_UNORM_LINEAR_NOTTYPELESS";
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB:
        return "B8G8R8A8_UNORM_SRGB";
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR:
        return "B8G8R8A8_UNORM_SRGB_LINEAR";
    case SurfaceFormat::B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS:
        return "B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS";
    case SurfaceFormat::B8G8R8X8_UNORM:
        return "B8G8R8X8_UNORM";
    case SurfaceFormat::B8G8R8X8_UNORM_LINEAR:
        return "B8G8R8X8_UNORM_LINEAR";
    case SurfaceFormat::B8G8R8X8_UNORM_SRGB:
        return "B8G8R8X8_UNORM_SRGB";
    case SurfaceFormat::R8G8B8A8_UNORM:
        return "R8G8B8A8_UNORM";
    case SurfaceFormat::R8G8B8A8_UNORM_SRGB:
        return "R8G8B8A8_UNORM_SRGB";
    case SurfaceFormat::R8G8B8A8_SNORM:
        return "R8G8B8A8_SNORM";
    case SurfaceFormat::R8G8B8A8_UINT:
        return "R8G8B8A8_UINT";
    case SurfaceFormat::R8G8B8A8_SINT:
        return "R8G8B8A8_SINT";
    case SurfaceFormat::BC1_UNORM:
        return "BC1_UNORM";
    case SurfaceFormat::BC1_UNORM_LINEAR:
        return "BC1_UNORM_LINEAR";
    case SurfaceFormat::BC1_UNORM_SRGB:
        return "BC1_UNORM_SRGB";
    case SurfaceFormat::BC2_UNORM:
        return "BC2_UNORM";
    case SurfaceFormat::BC2_UNORM_SRGB:
        return "BC2_UNORM_SRGB";
    case SurfaceFormat::BC3_UNORM:
        return "BC3_UNORM";
    case SurfaceFormat::BC3_UNORM_LINEAR:
        return "BC3_UNORM_LINEAR";
    case SurfaceFormat::BC3_UNORM_SRGB:
        return "BC3_UNORM_SRGB";
    case SurfaceFormat::BC4_UNORM:
        return "BC4_UNORM";
    case SurfaceFormat::BC5_UNORM:
        return "BC5_UNORM";
    case SurfaceFormat::BC6H_SF16:
        return "BC6H_SF16";
    case SurfaceFormat::BC6H_UF16:
        return "BC6H_UF16";
    case SurfaceFormat::BC7_UNORM:
        return "BC7_UNORM";
    case SurfaceFormat::BC7_UNORM_SRGB:
        return "BC7_UNORM_SRGB";
    case SurfaceFormat::D16_UNORM:
        return "D16_UNORM";
    case SurfaceFormat::D24_UNORM_S8_UINT:
        return "D24_UNORM_S8_UINT";
    case SurfaceFormat::D24_FLOAT_S8_UINT:
        return "D24_FLOAT_S8_UINT";
    case SurfaceFormat::D32_FLOAT:
        return "D32_FLOAT";
    case SurfaceFormat::D32_FLOAT_S8X24_UINT:
        return "D32_FLOAT_S8X24_UINT";
    case SurfaceFormat::R8_UNORM:
        return "R8_UNORM";
    case SurfaceFormat::R8_SNORM:
        return "R8_SNORM";
    case SurfaceFormat::R8_UNORM_LINEAR:
        return "R8_UNORM_LINEAR";
    case SurfaceFormat::R8_UINT:
        return "R8_UINT";
    case SurfaceFormat::A8_UNORM:
        return "A8_UNORM";
    case SurfaceFormat::A8_UNORM_LINEAR:
        return "A8_UNORM_LINEAR";
    case SurfaceFormat::R16_FLOAT:
        return "R16_FLOAT";
    case SurfaceFormat::R16_UNORM:
        return "R16_UNORM";
    case SurfaceFormat::R32_FLOAT:
        return "R32_FLOAT";
    case SurfaceFormat::R32_FLOAT_LINEAR:
        return "R32_FLOAT_LINEAR";
    case SurfaceFormat::R32_UINT:
        return "R32_UINT";
    case SurfaceFormat::R32_UINT_LINEAR:
        return "R32_UINT_LINEAR";
    case SurfaceFormat::A8L8_UNORM_LINEAR:
        return "A8L8_UNORM_LINEAR";
    case SurfaceFormat::R8G8_UNORM:
        return "R8G8_UNORM";
    case SurfaceFormat::R8G8_UNORM_LINEAR:
        return "R8G8_UNORM_LINEAR";
    case SurfaceFormat::R16G16_UNORM:
        return "R16G16_UNORM";
    case SurfaceFormat::R16G16_UNORM_LINEAR:
        return "R16G16_UNORM_LINEAR";
    case SurfaceFormat::R16G16_FLOAT:
        return "R16G16_FLOAT";
    case SurfaceFormat::R16G16_UINT:
        return "R16G16_UINT";
    case SurfaceFormat::R32G32_FLOAT:
        return "R32G32_FLOAT";
    case SurfaceFormat::R10G10B10A2_UNORM:
        return "R10G10B10A2_UNORM";
    case SurfaceFormat::R11G11B10_FLOAT:
        return "R11G11B10_FLOAT";
    case SurfaceFormat::R16G16B16A16_UNORM:
        return "R16G16B16A16_UNORM";
    case SurfaceFormat::R16G16B16A16_UINT:
        return "R16G16B16A16_UINT";
    case SurfaceFormat::R16G16B16A16_FLOAT:
        return "R16G16B16A16_FLOAT";
    case SurfaceFormat::R16G16B16A16_FLOAT_LINEAR:
        return "R16G16B16A16_FLOAT_LINEAR";
    case SurfaceFormat::R16G16B16A16_FLOAT_64:
        return "R16G16B16A16_FLOAT_64";
    case SurfaceFormat::R32G32_UINT:
        return "R32G32_UINT";
    case SurfaceFormat::R32G32B32A32_FLOAT:
        return "R32G32B32A32_FLOAT";
    case SurfaceFormat::R32G32B32A32_UINT:
        return "R32G32B32A32_UINT";
    default:
        return "Unknown";
    }
}
}  // namespace Device3D
