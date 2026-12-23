// The device layer's enumerations. Values are the PC build's: SurfaceFormat, PrimitiveType and LockType differ from
// the Xbox 360's.
#pragma once
#include "fc4.h"

namespace Device3D {
namespace SurfaceFormat {
enum Enum {
    B8G8R8A8_UNORM = 0,
    B8G8R8A8_UNORM_LINEAR = 1,
    B8G8R8A8_UNORM_LINEAR_NOTTYPELESS = 2,
    B8G8R8A8_UNORM_SRGB = 3,
    B8G8R8A8_UNORM_SRGB_LINEAR = 4,
    B8G8R8A8_UNORM_SRGB_LINEAR_NOTTYPELESS = 5,
    B8G8R8X8_UNORM = 6,
    B8G8R8X8_UNORM_LINEAR = 7,
    B8G8R8X8_UNORM_SRGB = 8,
    R8G8B8A8_UNORM = 9,
    R8G8B8A8_UNORM_SRGB = 10,
    R8G8B8A8_SNORM = 11,
    R8G8B8A8_UINT = 12,
    R8G8B8A8_SINT = 13,
    BC1_UNORM = 14,
    BC1_UNORM_LINEAR = 15,
    BC1_UNORM_SRGB = 16,
    BC2_UNORM = 17,
    BC2_UNORM_SRGB = 18,
    BC3_UNORM = 19,
    BC3_UNORM_LINEAR = 20,
    BC3_UNORM_SRGB = 21,
    BC4_UNORM = 22,
    BC5_UNORM = 23,
    BC6H_SF16 = 24,
    BC6H_UF16 = 25,
    BC7_UNORM = 26,
    BC7_UNORM_SRGB = 27,
    D16_UNORM = 28,
    D24_UNORM_S8_UINT = 29,
    D24_FLOAT_S8_UINT = 30,
    D32_FLOAT = 31,
    D32_FLOAT_S8X24_UINT = 32,
    R8_UNORM = 33,
    R8_SNORM = 34,
    R8_UNORM_LINEAR = 35,
    R8_UINT = 36,
    A8_UNORM = 37,
    A8_UNORM_LINEAR = 38,
    R16_FLOAT = 39,
    R16_UNORM = 40,
    R32_FLOAT = 41,
    R32_FLOAT_LINEAR = 42,
    R32_UINT = 43,
    R32_UINT_LINEAR = 44,
    A8L8_UNORM_LINEAR = 45,
    R8G8_UNORM = 46,
    R8G8_UNORM_LINEAR = 47,
    R16G16_UNORM = 48,
    R16G16_UNORM_LINEAR = 49,
    R16G16_FLOAT = 50,
    R16G16_UINT = 51,
    R32G32_FLOAT = 52,
    R10G10B10A2_UNORM = 53,
    R11G11B10_FLOAT = 54,
    R16G16B16A16_UNORM = 55,
    R16G16B16A16_UINT = 56,
    R16G16B16A16_FLOAT = 57,
    R16G16B16A16_FLOAT_LINEAR = 58,
    R16G16B16A16_FLOAT_64 = 59,
    R32G32_UINT = 60,
    R32G32B32A32_FLOAT = 61,
    R32G32B32A32_UINT = 62,
    Unknown = 63,
    Count = 64,
};
}  // namespace SurfaceFormat

namespace PrimitiveType {
enum Enum {
    TriangleList = 0,
    TriangleStrip = 1,
    QuadList = 2,  // no Direct3D 11 topology: draws nothing
    LineList = 3,
    LineStrip = 4,
    TriangleFan = 5,  // no topology either
    RectList = 6,     // nor for this one
    TrianglePatchList = 7,     // our name: patches of 3 control points
    QuadPatchList = 8,         // our name: patches of 4 control points
    LineListAdjacency = 9,     // our name
    Count = 10,
};
}

namespace LockType {
enum Enum {  // the values of D3D11_MAP, but for Normal
    Normal = 0,  // a copy in main memory, written to the whole buffer by Unlock
    ReadOnly = 1,
    Discard = 4,
    NoOverwrite = 5,
};
}

namespace MultiSampleType {
enum Enum { None = 0, NonMaskable = 1, Samples2 = 2, Samples4 = 3, Samples8 = 4, Samples16 = 5 };  // from the sample counts
}

namespace ColorSpace {
enum Enum { Linear = 0, sRGB = 1, Count = 2 };
}

namespace CubeMapFace {
enum Enum { PositiveX = 0, NegativeX = 1, PositiveY = 2, NegativeY = 3, PositiveZ = 4, NegativeZ = 5, Count = 6 };
}

namespace ClearMode {
enum Enum { ZBuffer = 0x1, StencilBuffer = 0x2, ColorBuffer = 0x10 };  // the first two are D3D11_CLEAR_FLAG's
}

namespace RTBlock {
// Who may use the device (CRenderDevice::SetDeviceAccess).
enum Enum { Free = 0, Flip = 1, Render = 2, Blocked = 3, BlockedFromFlip = 4, MAX = 0x7fffffff };
}

enum EMaxFrameInQueueForGPU {
    EDynamicBuffer_Single = 1,
    EDynamicBuffer_Double = 2,
    EDynamicBuffer_Triple = 3,
    EDynamicBuffer_Quadruple = 4,
    EDynamicBuffer_Max = 5,
};

enum EReadyLevel {
    EReadyLevel_NotReady = 0,
    EReadyLevel_Ready = 1,
    EReadyLevel_LostDeviceAndReset = 2,
    EReadyLevel_Reset = 3,
};

enum EOcclusionQuery { EOcclusionQuery_Issue = 0, EOcclusionQuery_Use = 1, EOcclusionQuery_IssueUse = 2 };
enum EOcclusionType { EOcclusion_Conditional = 0, EOcclusion_Query = 1 };

unsigned int GetSurfaceFormatBPP(SurfaceFormat::Enum format);
bool GetIsSurfaceSRGB(SurfaceFormat::Enum format);
const char* GetTextureFormatName(SurfaceFormat::Enum format);
}  // namespace Device3D

namespace VertexBufferCreationFlag {
enum Enum {
    NONE = 0x00,
    DYNAMIC = 0x01,
    FORCE_MAIN_RAM = 0x02,
    TBUFFER = 0x04,
    STAGING = 0x08,
    IMMUTABLE = 0x10,
    TBUFFER_RAW = 0x24,
};
}
namespace IndexBufferCreationFlag {
enum Enum {
    NONE = 0x00,
    DYNAMIC = 0x01,
    FORCE_MAIN_RAM = 0x02,
    TBUFFER = 0x04,
    STAGING = 0x08,
    IMMUTABLE = 0x10,
    TBUFFER_RAW = 0x24,
};
}
