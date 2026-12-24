// The part of D3D11 and DXGI 1.0 that the game uses, declared by us from the published API: no SDK header is needed to
// build or test. Interfaces list every method up to the last one used, in vtable order; a method the game doesn't call
// keeps its slot and its name but not its parameters (its slot number follows it) and must not be called through here.
#pragma once
#include "external/microsoft/win32.h"

using GUID = _GUID;

struct IUnknown {
    virtual long QueryInterface(const GUID& iid, void** object) = 0;
    virtual unsigned long AddRef() = 0;
    virtual unsigned long Release() = 0;
};

enum : unsigned long {
    DXGI_STATUS_OCCLUDED = 0x087A0001,
    DXGI_ERROR_DEVICE_REMOVED = 0x887A0005,
    DXGI_ERROR_DEVICE_RESET = 0x887A0007,
    D3D11_APPEND_ALIGNED_ELEMENT = 0xFFFFFFFF,
};

constexpr HRESULT E_FAIL = static_cast<HRESULT>(0x80004005);

enum DXGI_FORMAT {
    DXGI_FORMAT_UNKNOWN = 0,
    DXGI_FORMAT_R32G32B32A32_TYPELESS = 1,
    DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
    DXGI_FORMAT_R32G32B32A32_UINT = 3,
    DXGI_FORMAT_R32G32B32A32_SINT = 4,
    DXGI_FORMAT_R32G32B32_TYPELESS = 5,
    DXGI_FORMAT_R32G32B32_FLOAT = 6,
    DXGI_FORMAT_R32G32B32_UINT = 7,
    DXGI_FORMAT_R32G32B32_SINT = 8,
    DXGI_FORMAT_R16G16B16A16_TYPELESS = 9,
    DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
    DXGI_FORMAT_R16G16B16A16_UNORM = 11,
    DXGI_FORMAT_R16G16B16A16_UINT = 12,
    DXGI_FORMAT_R16G16B16A16_SNORM = 13,
    DXGI_FORMAT_R16G16B16A16_SINT = 14,
    DXGI_FORMAT_R32G32_TYPELESS = 15,
    DXGI_FORMAT_R32G32_FLOAT = 16,
    DXGI_FORMAT_R32G32_UINT = 17,
    DXGI_FORMAT_R32G32_SINT = 18,
    DXGI_FORMAT_R32G8X24_TYPELESS = 19,
    DXGI_FORMAT_D32_FLOAT_S8X24_UINT = 20,
    DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS = 21,
    DXGI_FORMAT_X32_TYPELESS_G8X24_UINT = 22,
    DXGI_FORMAT_R10G10B10A2_TYPELESS = 23,
    DXGI_FORMAT_R10G10B10A2_UNORM = 24,
    DXGI_FORMAT_R10G10B10A2_UINT = 25,
    DXGI_FORMAT_R11G11B10_FLOAT = 26,
    DXGI_FORMAT_R8G8B8A8_TYPELESS = 27,
    DXGI_FORMAT_R8G8B8A8_UNORM = 28,
    DXGI_FORMAT_R8G8B8A8_UNORM_SRGB = 29,
    DXGI_FORMAT_R8G8B8A8_UINT = 30,
    DXGI_FORMAT_R8G8B8A8_SNORM = 31,
    DXGI_FORMAT_R8G8B8A8_SINT = 32,
    DXGI_FORMAT_R16G16_TYPELESS = 33,
    DXGI_FORMAT_R16G16_FLOAT = 34,
    DXGI_FORMAT_R16G16_UNORM = 35,
    DXGI_FORMAT_R16G16_UINT = 36,
    DXGI_FORMAT_R16G16_SNORM = 37,
    DXGI_FORMAT_R16G16_SINT = 38,
    DXGI_FORMAT_R32_TYPELESS = 39,
    DXGI_FORMAT_D32_FLOAT = 40,
    DXGI_FORMAT_R32_FLOAT = 41,
    DXGI_FORMAT_R32_UINT = 42,
    DXGI_FORMAT_R32_SINT = 43,
    DXGI_FORMAT_R24G8_TYPELESS = 44,
    DXGI_FORMAT_D24_UNORM_S8_UINT = 45,
    DXGI_FORMAT_R24_UNORM_X8_TYPELESS = 46,
    DXGI_FORMAT_X24_TYPELESS_G8_UINT = 47,
    DXGI_FORMAT_R8G8_TYPELESS = 48,
    DXGI_FORMAT_R8G8_UNORM = 49,
    DXGI_FORMAT_R8G8_UINT = 50,
    DXGI_FORMAT_R8G8_SNORM = 51,
    DXGI_FORMAT_R8G8_SINT = 52,
    DXGI_FORMAT_R16_TYPELESS = 53,
    DXGI_FORMAT_R16_FLOAT = 54,
    DXGI_FORMAT_D16_UNORM = 55,
    DXGI_FORMAT_R16_UNORM = 56,
    DXGI_FORMAT_R16_UINT = 57,
    DXGI_FORMAT_R16_SNORM = 58,
    DXGI_FORMAT_R16_SINT = 59,
    DXGI_FORMAT_R8_TYPELESS = 60,
    DXGI_FORMAT_R8_UNORM = 61,
    DXGI_FORMAT_R8_UINT = 62,
    DXGI_FORMAT_R8_SNORM = 63,
    DXGI_FORMAT_R8_SINT = 64,
    DXGI_FORMAT_A8_UNORM = 65,
    DXGI_FORMAT_R1_UNORM = 66,
    DXGI_FORMAT_R9G9B9E5_SHAREDEXP = 67,
    DXGI_FORMAT_R8G8_B8G8_UNORM = 68,
    DXGI_FORMAT_G8R8_G8B8_UNORM = 69,
    DXGI_FORMAT_BC1_TYPELESS = 70,
    DXGI_FORMAT_BC1_UNORM = 71,
    DXGI_FORMAT_BC1_UNORM_SRGB = 72,
    DXGI_FORMAT_BC2_TYPELESS = 73,
    DXGI_FORMAT_BC2_UNORM = 74,
    DXGI_FORMAT_BC2_UNORM_SRGB = 75,
    DXGI_FORMAT_BC3_TYPELESS = 76,
    DXGI_FORMAT_BC3_UNORM = 77,
    DXGI_FORMAT_BC3_UNORM_SRGB = 78,
    DXGI_FORMAT_BC4_TYPELESS = 79,
    DXGI_FORMAT_BC4_UNORM = 80,
    DXGI_FORMAT_BC4_SNORM = 81,
    DXGI_FORMAT_BC5_TYPELESS = 82,
    DXGI_FORMAT_BC5_UNORM = 83,
    DXGI_FORMAT_BC5_SNORM = 84,
    DXGI_FORMAT_B5G6R5_UNORM = 85,
    DXGI_FORMAT_B5G5R5A1_UNORM = 86,
    DXGI_FORMAT_B8G8R8A8_UNORM = 87,
    DXGI_FORMAT_B8G8R8X8_UNORM = 88,
    DXGI_FORMAT_R10G10B10_XR_BIAS_A2_UNORM = 89,
    DXGI_FORMAT_B8G8R8A8_TYPELESS = 90,
    DXGI_FORMAT_B8G8R8A8_UNORM_SRGB = 91,
    DXGI_FORMAT_B8G8R8X8_TYPELESS = 92,
    DXGI_FORMAT_B8G8R8X8_UNORM_SRGB = 93,
    DXGI_FORMAT_BC6H_TYPELESS = 94,
    DXGI_FORMAT_BC6H_UF16 = 95,
    DXGI_FORMAT_BC6H_SF16 = 96,
    DXGI_FORMAT_BC7_TYPELESS = 97,
    DXGI_FORMAT_BC7_UNORM = 98,
    DXGI_FORMAT_BC7_UNORM_SRGB = 99,
};

struct DXGI_RATIONAL {
    unsigned int Numerator, Denominator;
};
struct DXGI_MODE_DESC {
    unsigned int Width, Height;
    DXGI_RATIONAL RefreshRate;
    DXGI_FORMAT Format;
    int ScanlineOrdering;
    int Scaling;
};
struct DXGI_SAMPLE_DESC {
    unsigned int Count, Quality;
};
enum DXGI_SWAP_EFFECT {  // the game uses the first; the flip model is the enhanced build's
    DXGI_SWAP_EFFECT_DISCARD, DXGI_SWAP_EFFECT_SEQUENTIAL,
    DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL = 3,  // Windows 8
    DXGI_SWAP_EFFECT_FLIP_DISCARD = 4,     // Windows 10
};
enum { DXGI_USAGE_SHADER_INPUT = 0x10, DXGI_USAGE_RENDER_TARGET_OUTPUT = 0x20, DXGI_USAGE_BACK_BUFFER = 0x40 };
enum { DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH = 2 };
enum { DXGI_PRESENT_TEST = 1 };
enum { DXGI_MWA_NO_WINDOW_CHANGES = 1, DXGI_MWA_NO_ALT_ENTER = 2, DXGI_MWA_NO_PRINT_SCREEN = 4 };
struct DXGI_SWAP_CHAIN_DESC {
    DXGI_MODE_DESC BufferDesc;
    DXGI_SAMPLE_DESC SampleDesc;
    unsigned int BufferUsage;
    unsigned int BufferCount;
    HWND OutputWindow;
    int Windowed;
    DXGI_SWAP_EFFECT SwapEffect;
    unsigned int Flags;
};
FC4_SIZE(DXGI_SWAP_CHAIN_DESC, 0x48);

struct __declspec(uuid("aec22fb8-76f3-4639-9be0-28eb43a67a2e")) IDXGIObject : IUnknown {
    virtual void SetPrivateData() = 0;  // 3
    virtual void SetPrivateDataInterface() = 0;  // 4
    virtual void GetPrivateData() = 0;  // 5
    virtual void GetParent() = 0;  // 6
};

struct IDXGIOutput : IDXGIObject {};
struct DXGI_ADAPTER_DESC {
    WCHAR Description[128];
    unsigned int VendorId, DeviceId, SubSysId, Revision;
    uint64 DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    unsigned long long AdapterLuid;
};
FC4_OFFSET(DXGI_ADAPTER_DESC, DedicatedVideoMemory, 0x110);
struct IDXGIAdapter : IDXGIObject {
    virtual void EnumOutputs() = 0;  // 7
    virtual HRESULT GetDesc(DXGI_ADAPTER_DESC* desc) = 0;
};
struct __declspec(uuid("310d36a0-d2e7-4c0a-aa04-6a9d23b8886a")) IDXGISwapChain : IDXGIObject {
    virtual void GetDevice() = 0;  // 7
    virtual HRESULT Present(unsigned int syncInterval, unsigned int flags) = 0;
    virtual HRESULT GetBuffer(unsigned int buffer, const GUID& iid, void** surface) = 0;
    virtual HRESULT SetFullscreenState(int fullscreen, IDXGIOutput* target) = 0;
    virtual HRESULT GetFullscreenState(int* fullscreen, IDXGIOutput** target) = 0;
    virtual HRESULT GetDesc(DXGI_SWAP_CHAIN_DESC* desc) = 0;
    virtual HRESULT ResizeBuffers(unsigned int bufferCount, unsigned int width, unsigned int height,
        DXGI_FORMAT format, unsigned int flags) = 0;
    virtual HRESULT ResizeTarget(const DXGI_MODE_DESC* mode) = 0;
    virtual HRESULT GetContainingOutput(IDXGIOutput** output) = 0;
};

struct __declspec(uuid("7b7166ec-21c7-44ae-b21a-c9ae321ae369")) IDXGIFactory : IDXGIObject {
    virtual HRESULT EnumAdapters(unsigned int index, IDXGIAdapter** adapter) = 0;
    virtual HRESULT MakeWindowAssociation(HWND window, unsigned int flags) = 0;
    virtual void GetWindowAssociation() = 0;  // 9
    virtual HRESULT CreateSwapChain(IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** swapChain) = 0;
};

enum D3D11_USAGE { D3D11_USAGE_DEFAULT, D3D11_USAGE_IMMUTABLE, D3D11_USAGE_DYNAMIC, D3D11_USAGE_STAGING };
enum {
    D3D11_BIND_VERTEX_BUFFER = 0x1,
    D3D11_BIND_INDEX_BUFFER = 0x2,
    D3D11_BIND_CONSTANT_BUFFER = 0x4,
    D3D11_BIND_SHADER_RESOURCE = 0x8,
    D3D11_BIND_RENDER_TARGET = 0x20,
    D3D11_BIND_DEPTH_STENCIL = 0x40,
    D3D11_BIND_UNORDERED_ACCESS = 0x80,
};
enum { D3D11_CPU_ACCESS_WRITE = 0x10000, D3D11_CPU_ACCESS_READ = 0x20000 };
enum { D3D11_RESOURCE_MISC_TEXTURECUBE = 0x4, D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS = 0x20 };
enum { D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS = 0x10, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED = 0x40 };
enum { D3D11_BUFFER_UAV_FLAG_RAW = 1, D3D11_BUFFER_UAV_FLAG_COUNTER = 4 };
enum D3D11_MAP {
    D3D11_MAP_READ = 1,
    D3D11_MAP_WRITE = 2,
    D3D11_MAP_READ_WRITE = 3,
    D3D11_MAP_WRITE_DISCARD = 4,
    D3D11_MAP_WRITE_NO_OVERWRITE = 5,
};
enum { D3D11_MAP_FLAG_DO_NOT_WAIT = 0x100000 };
enum D3D11_RESOURCE_DIMENSION {
    D3D11_RESOURCE_DIMENSION_UNKNOWN,
    D3D11_RESOURCE_DIMENSION_BUFFER,
    D3D11_RESOURCE_DIMENSION_TEXTURE1D,
    D3D11_RESOURCE_DIMENSION_TEXTURE2D,
    D3D11_RESOURCE_DIMENSION_TEXTURE3D,
};
enum D3D_PRIMITIVE_TOPOLOGY {
    D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED = 0,
    D3D11_PRIMITIVE_TOPOLOGY_POINTLIST = 1,
    D3D11_PRIMITIVE_TOPOLOGY_LINELIST = 2,
    D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP = 3,
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST = 4,
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP = 5,
    D3D11_PRIMITIVE_TOPOLOGY_LINELIST_ADJ = 10,
    D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST = 35,
    D3D11_PRIMITIVE_TOPOLOGY_4_CONTROL_POINT_PATCHLIST = 36,
};
using D3D11_PRIMITIVE_TOPOLOGY = D3D_PRIMITIVE_TOPOLOGY;
enum { D3D11_CLEAR_DEPTH = 1, D3D11_CLEAR_STENCIL = 2 };
enum { D3D11_FORMAT_SUPPORT_TEXTURE2D = 0x20 };
enum { D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL = 0xFFFFFFFF };

struct D3D11_BOX {
    unsigned int left, top, front, right, bottom, back;
};
struct D3D11_VIEWPORT {
    float TopLeftX, TopLeftY, Width, Height, MinDepth, MaxDepth;
};
enum D3D11_CULL_MODE { D3D11_CULL_NONE = 1, D3D11_CULL_FRONT = 2, D3D11_CULL_BACK = 3 };
enum D3D11_FILL_MODE { D3D11_FILL_WIREFRAME = 2, D3D11_FILL_SOLID = 3 };
struct D3D11_RASTERIZER_DESC {
    D3D11_FILL_MODE FillMode;
    D3D11_CULL_MODE CullMode;
    int FrontCounterClockwise;
    int DepthBias;
    float DepthBiasClamp, SlopeScaledDepthBias;
    int DepthClipEnable, ScissorEnable, MultisampleEnable, AntialiasedLineEnable;
};
struct D3D11_DEPTH_STENCILOP_DESC {
    unsigned int StencilFailOp, StencilDepthFailOp, StencilPassOp;  // D3D11_STENCIL_OP
    unsigned int StencilFunc;                                       // D3D11_COMPARISON_FUNC
};
struct D3D11_DEPTH_STENCIL_DESC {
    int DepthEnable;
    unsigned int DepthWriteMask;  // D3D11_DEPTH_WRITE_MASK
    unsigned int DepthFunc;
    int StencilEnable;
    unsigned char StencilReadMask, StencilWriteMask;
    D3D11_DEPTH_STENCILOP_DESC FrontFace, BackFace;
};
enum D3D11_BLEND {
    D3D11_BLEND_ZERO = 1,
    D3D11_BLEND_ONE = 2,
    D3D11_BLEND_SRC_COLOR = 3,
    D3D11_BLEND_INV_SRC_COLOR = 4,
    D3D11_BLEND_SRC_ALPHA = 5,
    D3D11_BLEND_INV_SRC_ALPHA = 6,
    D3D11_BLEND_DEST_ALPHA = 7,
    D3D11_BLEND_INV_DEST_ALPHA = 8,
    D3D11_BLEND_DEST_COLOR = 9,
    D3D11_BLEND_INV_DEST_COLOR = 10,
    D3D11_BLEND_SRC_ALPHA_SAT = 11,
    D3D11_BLEND_BLEND_FACTOR = 14,
    D3D11_BLEND_INV_BLEND_FACTOR = 15,
    D3D11_BLEND_SRC1_COLOR = 16,
    D3D11_BLEND_INV_SRC1_COLOR = 17,
    D3D11_BLEND_SRC1_ALPHA = 18,
    D3D11_BLEND_INV_SRC1_ALPHA = 19,
};
struct D3D11_RENDER_TARGET_BLEND_DESC {
    int BlendEnable;
    D3D11_BLEND SrcBlend, DestBlend;
    unsigned int BlendOp;  // D3D11_BLEND_OP
    D3D11_BLEND SrcBlendAlpha, DestBlendAlpha;
    unsigned int BlendOpAlpha;
    unsigned char RenderTargetWriteMask;
};
struct D3D11_BLEND_DESC {
    int AlphaToCoverageEnable, IndependentBlendEnable;
    D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8];
};
struct D3D11_INPUT_ELEMENT_DESC {
    const char* SemanticName;
    unsigned int SemanticIndex;
    DXGI_FORMAT Format;
    unsigned int InputSlot, AlignedByteOffset;
    unsigned int InputSlotClass;  // D3D11_INPUT_CLASSIFICATION
    unsigned int InstanceDataStepRate;
};
enum D3D11_QUERY { D3D11_QUERY_EVENT = 0, D3D11_QUERY_OCCLUSION = 1 };
struct D3D11_QUERY_DESC {
    D3D11_QUERY Query;
    unsigned int MiscFlags;
};
struct D3D11_BUFFER_DESC {
    unsigned int ByteWidth;
    D3D11_USAGE Usage;
    unsigned int BindFlags, CPUAccessFlags, MiscFlags, StructureByteStride;
};
struct D3D11_TEXTURE1D_DESC {
    unsigned int Width, MipLevels, ArraySize;
    DXGI_FORMAT Format;
    D3D11_USAGE Usage;
    unsigned int BindFlags, CPUAccessFlags, MiscFlags;
};
struct D3D11_TEXTURE2D_DESC {
    unsigned int Width, Height, MipLevels, ArraySize;
    DXGI_FORMAT Format;
    DXGI_SAMPLE_DESC SampleDesc;
    D3D11_USAGE Usage;
    unsigned int BindFlags, CPUAccessFlags, MiscFlags;
};
struct D3D11_TEXTURE3D_DESC {
    unsigned int Width, Height, Depth, MipLevels;
    DXGI_FORMAT Format;
    D3D11_USAGE Usage;
    unsigned int BindFlags, CPUAccessFlags, MiscFlags;
};
struct D3D11_SUBRESOURCE_DATA {
    const void* pSysMem;
    unsigned int SysMemPitch, SysMemSlicePitch;
};
struct D3D11_MAPPED_SUBRESOURCE {
    void* pData;
    unsigned int RowPitch, DepthPitch;
};

enum D3D_SRV_DIMENSION {
    D3D11_SRV_DIMENSION_UNKNOWN,
    D3D11_SRV_DIMENSION_BUFFER,
    D3D11_SRV_DIMENSION_TEXTURE1D,
    D3D11_SRV_DIMENSION_TEXTURE1DARRAY,
    D3D11_SRV_DIMENSION_TEXTURE2D,
    D3D11_SRV_DIMENSION_TEXTURE2DARRAY,
    D3D11_SRV_DIMENSION_TEXTURE2DMS,
    D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY,
    D3D11_SRV_DIMENSION_TEXTURE3D,
    D3D11_SRV_DIMENSION_TEXTURECUBE,
    D3D11_SRV_DIMENSION_TEXTURECUBEARRAY,
    D3D11_SRV_DIMENSION_BUFFEREX,
};
enum D3D11_RTV_DIMENSION {
    D3D11_RTV_DIMENSION_UNKNOWN,
    D3D11_RTV_DIMENSION_BUFFER,
    D3D11_RTV_DIMENSION_TEXTURE1D,
    D3D11_RTV_DIMENSION_TEXTURE1DARRAY,
    D3D11_RTV_DIMENSION_TEXTURE2D,
    D3D11_RTV_DIMENSION_TEXTURE2DARRAY,
    D3D11_RTV_DIMENSION_TEXTURE2DMS,
    D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY,
    D3D11_RTV_DIMENSION_TEXTURE3D,
};
enum D3D11_DSV_DIMENSION {
    D3D11_DSV_DIMENSION_UNKNOWN,
    D3D11_DSV_DIMENSION_TEXTURE1D,
    D3D11_DSV_DIMENSION_TEXTURE1DARRAY,
    D3D11_DSV_DIMENSION_TEXTURE2D,
    D3D11_DSV_DIMENSION_TEXTURE2DARRAY,
    D3D11_DSV_DIMENSION_TEXTURE2DMS,
    D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY,
};
enum D3D11_UAV_DIMENSION {
    D3D11_UAV_DIMENSION_UNKNOWN,
    D3D11_UAV_DIMENSION_BUFFER,
    D3D11_UAV_DIMENSION_TEXTURE1D,
    D3D11_UAV_DIMENSION_TEXTURE1DARRAY,
    D3D11_UAV_DIMENSION_TEXTURE2D,
    D3D11_UAV_DIMENSION_TEXTURE2DARRAY,
    D3D11_UAV_DIMENSION_TEXTURE3D = 8,
};
enum { D3D11_DSV_READ_ONLY_DEPTH = 1, D3D11_DSV_READ_ONLY_STENCIL = 2 };
enum { D3D11_BUFFEREX_SRV_FLAG_RAW = 1 };

struct D3D11_SHADER_RESOURCE_VIEW_DESC {
    DXGI_FORMAT Format;
    D3D_SRV_DIMENSION ViewDimension;
    union {
        struct { unsigned int FirstElement, NumElements; } Buffer;
        struct { unsigned int MostDetailedMip, MipLevels; } Texture1D;
        struct { unsigned int MostDetailedMip, MipLevels, FirstArraySlice, ArraySize; } Texture1DArray;
        struct { unsigned int MostDetailedMip, MipLevels; } Texture2D;
        struct { unsigned int MostDetailedMip, MipLevels, FirstArraySlice, ArraySize; } Texture2DArray;
        struct { unsigned int FirstArraySlice, ArraySize; } Texture2DMSArray;
        struct { unsigned int MostDetailedMip, MipLevels; } Texture3D;
        struct { unsigned int MostDetailedMip, MipLevels; } TextureCube;
        struct { unsigned int MostDetailedMip, MipLevels, First2DArrayFace, NumCubes; } TextureCubeArray;
        struct { unsigned int FirstElement, NumElements, Flags; } BufferEx;
    };
};
FC4_SIZE(D3D11_SHADER_RESOURCE_VIEW_DESC, 0x18);
struct D3D11_RENDER_TARGET_VIEW_DESC {
    DXGI_FORMAT Format;
    D3D11_RTV_DIMENSION ViewDimension;
    union {
        struct { unsigned int MipSlice; } Texture1D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture1DArray;
        struct { unsigned int MipSlice; } Texture2D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture2DArray;
        struct { unsigned int FirstArraySlice, ArraySize; } Texture2DMSArray;
        struct { unsigned int MipSlice, FirstWSlice, WSize; } Texture3D;
    };
};
FC4_SIZE(D3D11_RENDER_TARGET_VIEW_DESC, 0x14);
struct D3D11_DEPTH_STENCIL_VIEW_DESC {
    DXGI_FORMAT Format;
    D3D11_DSV_DIMENSION ViewDimension;
    unsigned int Flags;
    union {
        struct { unsigned int MipSlice; } Texture1D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture1DArray;
        struct { unsigned int MipSlice; } Texture2D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture2DArray;
        struct { unsigned int FirstArraySlice, ArraySize; } Texture2DMSArray;
    };
};
FC4_SIZE(D3D11_DEPTH_STENCIL_VIEW_DESC, 0x18);
struct D3D11_UNORDERED_ACCESS_VIEW_DESC {
    DXGI_FORMAT Format;
    D3D11_UAV_DIMENSION ViewDimension;
    union {
        struct { unsigned int FirstElement, NumElements, Flags; } Buffer;
        struct { unsigned int MipSlice; } Texture1D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture1DArray;
        struct { unsigned int MipSlice; } Texture2D;
        struct { unsigned int MipSlice, FirstArraySlice, ArraySize; } Texture2DArray;
        struct { unsigned int MipSlice, FirstWSlice, WSize; } Texture3D;
    };
};
FC4_SIZE(D3D11_UNORDERED_ACCESS_VIEW_DESC, 0x14);

struct ID3D11DeviceChild : IUnknown {
    virtual void GetDevice() = 0;  // 3
    virtual void GetPrivateData() = 0;  // 4
    virtual void SetPrivateData() = 0;  // 5
    virtual void SetPrivateDataInterface() = 0;  // 6
};
struct ID3D11Resource : ID3D11DeviceChild {
    virtual void GetType(D3D11_RESOURCE_DIMENSION* dimension) = 0;
    virtual void SetEvictionPriority() = 0;  // 8
    virtual void GetEvictionPriority() = 0;  // 9
};
struct ID3D11Buffer : ID3D11Resource {
    virtual void GetDesc(D3D11_BUFFER_DESC* desc) = 0;
};
struct ID3D11Texture1D : ID3D11Resource {
    virtual void GetDesc(D3D11_TEXTURE1D_DESC* desc) = 0;
};
struct __declspec(uuid("6f15aaf2-d208-4e89-9ab4-489535d34f9c")) ID3D11Texture2D : ID3D11Resource {
    virtual void GetDesc(D3D11_TEXTURE2D_DESC* desc) = 0;
};
struct ID3D11Texture3D : ID3D11Resource {
    virtual void GetDesc(D3D11_TEXTURE3D_DESC* desc) = 0;
};
struct ID3D11ShaderResourceView : ID3D11DeviceChild {};
struct ID3D11RenderTargetView : ID3D11DeviceChild {};
struct ID3D11DepthStencilView : ID3D11DeviceChild {};
struct ID3D11UnorderedAccessView : ID3D11DeviceChild {};
struct ID3D11InputLayout : ID3D11DeviceChild {};
struct ID3D11VertexShader : ID3D11DeviceChild {};
struct ID3D11HullShader : ID3D11DeviceChild {};
struct ID3D11DomainShader : ID3D11DeviceChild {};
struct ID3D11GeometryShader : ID3D11DeviceChild {};
struct ID3D11PixelShader : ID3D11DeviceChild {};
struct ID3D11ComputeShader : ID3D11DeviceChild {};
struct ID3D11ClassInstance : ID3D11DeviceChild {};
struct ID3D11ClassLinkage : ID3D11DeviceChild {};
struct ID3D11BlendState : ID3D11DeviceChild {};
struct ID3D11DepthStencilState : ID3D11DeviceChild {};
struct ID3D11RasterizerState : ID3D11DeviceChild {};
struct ID3D11SamplerState : ID3D11DeviceChild {};
struct ID3D11Asynchronous : ID3D11DeviceChild {
    virtual unsigned int GetDataSize() = 0;
};
struct ID3D11Query : ID3D11Asynchronous {
    virtual void GetDesc(D3D11_QUERY_DESC* desc) = 0;
};
struct ID3D11DeviceContext;
struct ID3D11CommandList;

struct ID3D11DeviceContext : ID3D11DeviceChild {
    virtual void VSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void PSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void PSSetShader(ID3D11PixelShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void PSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void VSSetShader(ID3D11VertexShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void DrawIndexed(unsigned int indexCount, unsigned int startIndex, int baseVertex) = 0;
    virtual void Draw(unsigned int vertexCount, unsigned int startVertex) = 0;
    virtual HRESULT Map(ID3D11Resource* resource, unsigned int subresource, D3D11_MAP type, unsigned int flags,
        D3D11_MAPPED_SUBRESOURCE* mapped) = 0;
    virtual void Unmap(ID3D11Resource* resource, unsigned int subresource) = 0;
    virtual void PSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void IASetInputLayout(ID3D11InputLayout* layout) = 0;
    virtual void IASetVertexBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers,
        const unsigned int* strides, const unsigned int* offsets) = 0;
    virtual void IASetIndexBuffer(ID3D11Buffer* buffer, DXGI_FORMAT format, unsigned int offset) = 0;
    virtual void DrawIndexedInstanced(unsigned int indexCount, unsigned int instanceCount,
        unsigned int startIndex, int baseVertex, unsigned int startInstance) = 0;
    virtual void DrawInstanced(unsigned int vertexCount, unsigned int instanceCount, unsigned int startVertex,
        unsigned int startInstance) = 0;
    virtual void GSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void GSSetShader(ID3D11GeometryShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY topology) = 0;
    virtual void VSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void VSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void Begin(ID3D11Asynchronous* query) = 0;
    virtual void End(ID3D11Asynchronous* query) = 0;
    virtual HRESULT GetData(ID3D11Asynchronous* query, void* data, unsigned int size, unsigned int flags) = 0;
    virtual void SetPredication() = 0;  // 30
    virtual void GSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void GSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void OMSetRenderTargets(unsigned int count, ID3D11RenderTargetView* const* views,
        ID3D11DepthStencilView* depthStencil) = 0;
    virtual void OMSetRenderTargetsAndUnorderedAccessViews(unsigned int count,
        ID3D11RenderTargetView* const* views, ID3D11DepthStencilView* depthStencil, unsigned int startUav,
        unsigned int uavCount, ID3D11UnorderedAccessView* const* uavs, const unsigned int* initialCounts) = 0;
    virtual void OMSetBlendState(ID3D11BlendState* state, const float* blendFactor, unsigned int sampleMask) = 0;
    virtual void OMSetDepthStencilState(ID3D11DepthStencilState* state, unsigned int stencilRef) = 0;
    virtual void SOSetTargets() = 0;  // 37
    virtual void DrawAuto() = 0;  // 38
    virtual void DrawIndexedInstancedIndirect() = 0;  // 39
    virtual void DrawInstancedIndirect() = 0;  // 40
    virtual void Dispatch(unsigned int x, unsigned int y, unsigned int z) = 0;
    virtual void DispatchIndirect() = 0;  // 42
    virtual void RSSetState(ID3D11RasterizerState* state) = 0;
    virtual void RSSetViewports(unsigned int count, const D3D11_VIEWPORT* viewports) = 0;
    virtual void RSSetScissorRects(unsigned int count, const RECT* rects) = 0;
    virtual void CopySubresourceRegion(ID3D11Resource* to, unsigned int toSubresource, unsigned int x,
        unsigned int y, unsigned int z, ID3D11Resource* from, unsigned int fromSubresource, const D3D11_BOX* box) = 0;
    virtual void CopyResource(ID3D11Resource* to, ID3D11Resource* from) = 0;
    virtual void UpdateSubresource(ID3D11Resource* to, unsigned int subresource, const D3D11_BOX* box,
        const void* data, unsigned int rowPitch, unsigned int depthPitch) = 0;
    virtual void CopyStructureCount() = 0;  // 49
    virtual void ClearRenderTargetView(ID3D11RenderTargetView* view, const float* color) = 0;
    virtual void ClearUnorderedAccessViewUint() = 0;  // 51
    virtual void ClearUnorderedAccessViewFloat() = 0;  // 52
    virtual void ClearDepthStencilView(ID3D11DepthStencilView* view, unsigned int flags, float depth,
        unsigned char stencil) = 0;
    virtual void GenerateMips() = 0;  // 54
    virtual void SetResourceMinLOD() = 0;  // 55
    virtual void GetResourceMinLOD() = 0;  // 56
    virtual void ResolveSubresource(ID3D11Resource* to, unsigned int toSubresource, ID3D11Resource* from,
        unsigned int fromSubresource, DXGI_FORMAT format) = 0;
    virtual void ExecuteCommandList() = 0;  // 58
    virtual void HSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void HSSetShader(ID3D11HullShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void HSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void HSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void DSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void DSSetShader(ID3D11DomainShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void DSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void DSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void CSSetShaderResources(unsigned int startSlot, unsigned int count,
        ID3D11ShaderResourceView* const* views) = 0;
    virtual void CSSetUnorderedAccessViews(unsigned int startSlot, unsigned int count,
        ID3D11UnorderedAccessView* const* uavs, const unsigned int* initialCounts) = 0;
    virtual void CSSetShader(ID3D11ComputeShader* shader, ID3D11ClassInstance* const* instances,
        unsigned int count) = 0;
    virtual void CSSetSamplers(unsigned int startSlot, unsigned int count, ID3D11SamplerState* const* samplers) = 0;
    virtual void CSSetConstantBuffers(unsigned int startSlot, unsigned int count, ID3D11Buffer* const* buffers) = 0;
    virtual void VSGetConstantBuffers() = 0;  // 72
    virtual void PSGetShaderResources() = 0;  // 73
    virtual void PSGetShader() = 0;  // 74
    virtual void PSGetSamplers() = 0;  // 75
    virtual void VSGetShader() = 0;  // 76
    virtual void PSGetConstantBuffers() = 0;  // 77
    virtual void IAGetInputLayout() = 0;  // 78
    virtual void IAGetVertexBuffers() = 0;  // 79
    virtual void IAGetIndexBuffer() = 0;  // 80
    virtual void GSGetConstantBuffers() = 0;  // 81
    virtual void GSGetShader() = 0;  // 82
    virtual void IAGetPrimitiveTopology() = 0;  // 83
    virtual void VSGetShaderResources() = 0;  // 84
    virtual void VSGetSamplers() = 0;  // 85
    virtual void GetPredication() = 0;  // 86
    virtual void GSGetShaderResources() = 0;  // 87
    virtual void GSGetSamplers() = 0;  // 88
    virtual void OMGetRenderTargets() = 0;  // 89
    virtual void OMGetRenderTargetsAndUnorderedAccessViews() = 0;  // 90
    virtual void OMGetBlendState() = 0;  // 91
    virtual void OMGetDepthStencilState() = 0;  // 92
    virtual void SOGetTargets() = 0;  // 93
    virtual void RSGetState() = 0;  // 94
    virtual void RSGetViewports() = 0;  // 95
    virtual void RSGetScissorRects() = 0;  // 96
    virtual void HSGetShaderResources() = 0;  // 97
    virtual void HSGetShader() = 0;  // 98
    virtual void HSGetSamplers() = 0;  // 99
    virtual void HSGetConstantBuffers() = 0;  // 100
    virtual void DSGetShaderResources() = 0;  // 101
    virtual void DSGetShader() = 0;  // 102
    virtual void DSGetSamplers() = 0;  // 103
    virtual void DSGetConstantBuffers() = 0;  // 104
    virtual void CSGetShaderResources() = 0;  // 105
    virtual void CSGetUnorderedAccessViews() = 0;  // 106
    virtual void CSGetShader() = 0;  // 107
    virtual void CSGetSamplers() = 0;  // 108
    virtual void CSGetConstantBuffers() = 0;  // 109
    virtual void ClearState() = 0;
    virtual void Flush() = 0;
};

enum D3D11_FEATURE { D3D11_FEATURE_THREADING };
struct D3D11_FEATURE_DATA_THREADING {
    int DriverConcurrentCreates, DriverCommandLists;
};

struct ID3D11Device : IUnknown {
    virtual HRESULT CreateBuffer(const D3D11_BUFFER_DESC* desc, const D3D11_SUBRESOURCE_DATA* data,
        ID3D11Buffer** buffer) = 0;
    virtual void CreateTexture1D() = 0;  // 4
    virtual HRESULT CreateTexture2D(const D3D11_TEXTURE2D_DESC* desc, const D3D11_SUBRESOURCE_DATA* data,
        ID3D11Texture2D** texture) = 0;
    virtual HRESULT CreateTexture3D(const D3D11_TEXTURE3D_DESC* desc, const D3D11_SUBRESOURCE_DATA* data,
        ID3D11Texture3D** texture) = 0;
    virtual HRESULT CreateShaderResourceView(ID3D11Resource* resource,
        const D3D11_SHADER_RESOURCE_VIEW_DESC* desc, ID3D11ShaderResourceView** view) = 0;
    virtual HRESULT CreateUnorderedAccessView(ID3D11Resource* resource,
        const D3D11_UNORDERED_ACCESS_VIEW_DESC* desc, ID3D11UnorderedAccessView** view) = 0;
    virtual HRESULT CreateRenderTargetView(ID3D11Resource* resource, const D3D11_RENDER_TARGET_VIEW_DESC* desc,
        ID3D11RenderTargetView** view) = 0;
    virtual HRESULT CreateDepthStencilView(ID3D11Resource* resource, const D3D11_DEPTH_STENCIL_VIEW_DESC* desc,
        ID3D11DepthStencilView** view) = 0;
    virtual HRESULT CreateInputLayout(const D3D11_INPUT_ELEMENT_DESC* elements, unsigned int elementCount,
        const void* signature, uint64 signatureSize, ID3D11InputLayout** layout) = 0;
    virtual void CreateVertexShader() = 0;  // 12
    virtual void CreateGeometryShader() = 0;  // 13
    virtual void CreateGeometryShaderWithStreamOutput() = 0;  // 14
    virtual void CreatePixelShader() = 0;  // 15
    virtual void CreateHullShader() = 0;  // 16
    virtual void CreateDomainShader() = 0;  // 17
    virtual void CreateComputeShader() = 0;  // 18
    virtual void CreateClassLinkage() = 0;  // 19
    virtual HRESULT CreateBlendState(const D3D11_BLEND_DESC* desc, ID3D11BlendState** state) = 0;  // 20
    virtual HRESULT CreateDepthStencilState(const D3D11_DEPTH_STENCIL_DESC* desc, ID3D11DepthStencilState** state) = 0;
    virtual HRESULT CreateRasterizerState(const D3D11_RASTERIZER_DESC* desc, ID3D11RasterizerState** state) = 0;
    virtual void CreateSamplerState() = 0;  // 23
    virtual HRESULT CreateQuery(const D3D11_QUERY_DESC* desc, ID3D11Query** query) = 0;  // 24
    virtual void CreatePredicate() = 0;  // 25
    virtual void CreateCounter() = 0;  // 26
    virtual HRESULT CreateDeferredContext(unsigned int flags, ID3D11DeviceContext** context) = 0;
    virtual void OpenSharedResource() = 0;  // 28
    virtual HRESULT CheckFormatSupport(DXGI_FORMAT format, unsigned int* support) = 0;
    virtual HRESULT CheckMultisampleQualityLevels(DXGI_FORMAT format, unsigned int sampleCount,
        unsigned int* levels) = 0;
    virtual void CheckCounterInfo() = 0;  // 31
    virtual void CheckCounter() = 0;  // 32
    virtual HRESULT CheckFeatureSupport(D3D11_FEATURE feature, void* data, unsigned int size) = 0;
    virtual void GetPrivateData() = 0;  // 34
    virtual void SetPrivateData() = 0;  // 35
    virtual void SetPrivateDataInterface() = 0;  // 36
    virtual void GetFeatureLevel() = 0;  // 37
    virtual void GetCreationFlags() = 0;  // 38
    virtual HRESULT GetDeviceRemovedReason() = 0;
};

enum D3D_FEATURE_LEVEL { D3D_FEATURE_LEVEL_10_0 = 0xa000, D3D_FEATURE_LEVEL_10_1 = 0xa100, D3D_FEATURE_LEVEL_11_0 = 0xb000 };
enum D3D_DRIVER_TYPE { D3D_DRIVER_TYPE_UNKNOWN };
enum { D3D11_SDK_VERSION = 7 };

// The game's own thunks to its imports.
extern "C" HRESULT CreateDXGIFactory(const GUID& iid, void** factory);
extern "C" HRESULT D3D11CreateDevice(IDXGIAdapter* adapter, D3D_DRIVER_TYPE driverType, void* software, unsigned int flags,
                                     const D3D_FEATURE_LEVEL* levels, unsigned int levelCount, unsigned int sdkVersion,
                                     ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context);
