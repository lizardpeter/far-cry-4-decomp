// The engine's device layer over Vulkan, called as the game calls it (engine.py builds and runs this in wine). A frame
// is drawn with a real pair of shaders through CShaderHandler's functions, copied, read back and compared; then the
// other resources, streaming, queries and the window.
#include "code/core/basic/recreatableresource.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/datablob.h"
#include "code/graphicstoolbox/device3d/constantbuffer.h"
#include "code/graphicstoolbox/device3d/indexbuffer.h"
#include "code/graphicstoolbox/device3d/occlusiontest.h"
#include "code/graphicstoolbox/device3d/structuredbuffer.h"
#include "code/graphicstoolbox/device3d/vertexbuffer.h"
#include "code/graphicstoolbox/device3d/vertexdeclaration.h"
#include "code/graphicstoolbox/renderstats.h"
#include "code/graphicstoolbox/rendercaps.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderstatecachenative.h"
#include "external/directxtex/directxtex.h"
#include "framepacing/framepacer.h"
#include "present/present.h"
#include "present/reflex.h"
#include "runtime/settings.h"
#include "vulkan/engine/engine.h"

using namespace Device3D;

FC4_CRT int printf(const char* format, ...);
FC4_CRT int fflush(void* file);
FC4_CRT void* __iob_func();
FC4_CRT int setvbuf(void* file, char* buffer, int mode, uint64 size);
FC4_CRT void* calloc(uint64 count, uint64 size);
FC4_CRT void free(void* block);
FC4_CRT void exit(int code);
FC4_CRT void* fopen(const char* name, const char* mode);
FC4_CRT uint64 fread(void* data, uint64 size, uint64 count, void* file);
extern "C" __declspec(dllimport) void* CreateWindowExA(unsigned long, const char*, const char*, unsigned long, int, int,
                                                       int, int, void*, void*, void*, void*);
extern "C" __declspec(dllimport) int VirtualProtect(void*, uint64, unsigned long, unsigned long*);

extern "C" __declspec(dllimport) void* GetModuleHandleA(const char* name);
extern "C" __declspec(dllimport) int SetForegroundWindow(void* window);
extern "C" __declspec(dllimport) void* GetForegroundWindow();
extern "C" __declspec(dllimport) int PeekMessageA(void* message, void* window, uint32 first, uint32 last,
                                                  uint32 remove);
extern "C" __declspec(dllimport) long long DispatchMessageA(const void* message);
extern "C" __declspec(dllimport) long long SendMessageA(void* window, uint32 message, uint64 wParam, long long lParam);
extern "C" __declspec(dllimport) void Sleep(unsigned long milliseconds);
extern "C" __declspec(dllimport) void* SetUnhandledExceptionFilter(long (*filter)(void**));

static int s_failures;
#define CHECK(condition, ...)                   \
    do {                                        \
        if (!(condition)) {                     \
            ++s_failures;                       \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__);                \
            printf(" [%s]\n", gfxVk.error);     \
        }                                       \
    } while (0)

// ---- what the engine has beside src/ ----
extern "C" void TestMissing(const char* name) {
    printf("FAIL: %s was called, which neither src/ nor this test has\n", name);
    fflush(nullptr);
    exit(1);
}
void EnhancedLog(const char* text) {
    printf("  log: %s\n", text);
}
void EnhancedLog(const char* text, uint64 hex) {
    printf("  log: %s %llX\n", text, hex);
}
const wchar_t* EnhancedFolder() {
    return L"";
}

void* CMemMng::NMalloc(uint32 size, uint32) {
    return calloc(1, size ? size : 1);
}
void CMemMng::NFree(void* block) {
    free(block);
}

using TreeNodeBase = Gear::SacRBTreeBase::TreeNodeBase;
struct ViewNode : TreeNodeBase {
    uint32 m_key;
    void* m_view;
};
struct TestMap {
    TreeNodeBase m_header;
    unsigned int m_count;
};
// Every node to the right of the one before: enough for a tree of a few views
extern "C" void* TestMapReference(TestMap* map, const uint32* key) {
    TreeNodeBase** link = &map->m_header.m_parent;
    TreeNodeBase* parent = &map->m_header;
    while (*link) {
        ViewNode* node = static_cast<ViewNode*>(*link);
        if (node->m_key == *key)
            return &node->m_key;
        parent = node;
        link = *key < node->m_key ? &node->m_left : &node->m_right;
    }
    ViewNode* node = static_cast<ViewNode*>(calloc(1, sizeof(ViewNode)));
    node->m_key = *key;
    node->m_parent = parent;
    *link = node;
    ++map->m_count;
    TreeNodeBase* first = map->m_header.m_parent;
    while (first->m_left)
        first = first->m_left;
    map->m_header.m_left = first;
    return &node->m_key;
}
extern "C" void TestMapClear(TestMap* map, TreeNodeBase* node) {
    if (!node)
        return;
    TestMapClear(map, node->m_left);
    TestMapClear(map, node->m_right);
    free(node);
}
Gear::SacRBTreeBase::SacRBTreeBase() {}
void Gear::SacRBTreeBase::Init() {
    m_header.m_left = m_header.m_right = &m_header;
    m_header.m_parent = nullptr;
    m_count = 0;
}
TreeNodeBase* TreeNodeBase::Successor(TreeNodeBase* node) {
    if (node->m_right) {
        for (node = node->m_right; node->m_left;)
            node = node->m_left;
        return node;
    }
    TreeNodeBase* parent = node->m_parent;
    while (parent->m_parent && node == parent->m_right && parent->m_parent != node) {
        node = parent;
        parent = parent->m_parent;
    }
    return parent;
}

void Gear::AdaptiveLock::Lock() {}
void Gear::AdaptiveLock::Unlock() {}

struct TestVector {
    unsigned char* m_data;
    ndVectorTracker<32, 5, 26> m_properties;
};
static void* MoreItems(TestVector* vector, void* at, uint64 count, uint64 size) {
    const uint64 index = (static_cast<unsigned char*>(at) - vector->m_data) / size, old = vector->m_properties.m_size;
    unsigned char* data = static_cast<unsigned char*>(calloc(old + count, size));
    if (old) {
        memcpy(data, vector->m_data, index * size);
        memcpy(data + (index + count) * size, vector->m_data + index * size, (old - index) * size);
    }
    vector->m_data = data;  // the old one is left
    vector->m_properties.m_size = static_cast<uint32>(old + count);
    return data + index * size;
}
extern "C" void* TestSwapChainsMoreItems(TestVector* vector, void* at, uint64 count) {
    return MoreItems(vector, at, count, sizeof(CRenderDeviceD3D11::CSwapChain));
}
extern "C" void* TestPairsMoreItems(TestVector* vector, void* at, uint64 count) {
    return MoreItems(vector, at, count, 8);
}
extern "C" void TestCharsResize(TestVector* vector, uint64 size) {
    vector->m_data = static_cast<unsigned char*>(calloc(size + 1, 1));
    vector->m_properties.m_size = static_cast<uint32>(size);
}
extern "C" void TestCharsFree(TestVector* vector) {
    *vector = {};
}
struct StatesEntry {
    uint64 m_id;
    void* m_objects[3];
};
extern "C" StatesEntry* TestStatesFind(TestVector* vector, uint64 id) {
    StatesEntry* entries = reinterpret_cast<StatesEntry*>(vector->m_data);
    uint32 i = 0;
    while (i < vector->m_properties.m_size && entries[i].m_id != id)
        ++i;
    return entries + i;
}
extern "C" void* TestStatesReference(TestVector* vector, uint64 id) {
    StatesEntry* entry = TestStatesFind(vector, id);
    if (entry == reinterpret_cast<StatesEntry*>(vector->m_data) + vector->m_properties.m_size) {
        entry = static_cast<StatesEntry*>(MoreItems(vector, entry, 1, sizeof(StatesEntry)));
        entry->m_id = id;
    }
    return entry->m_objects;
}

FC4_EXTERN void* s_stats __asm__("?ms_instance@CRenderStats@@0PEAV1@EA");
struct TestConfig : CRenderConfig {
    static void Set(CRenderConfig* config) { ms_instance = config; }
};
static uint32 s_width = 128, s_height = 96;
uint32 CRenderConfig::GetResolutionX() const {
    return s_width;
}
uint32 CRenderConfig::GetResolutionY() const {
    return s_height;
}
uint32 CRenderConfig::GetWindowResolutionX() const {
    return s_width;
}
uint32 CRenderConfig::GetWindowResolutionY() const {
    return s_height;
}

class CConstantBufferPool {
public:
    void ResetPool();
};
void CConstantBufferPool::ResetPool() {}
class CSystemDetectionHelper {
public:
    static void UpdateDxFutureLevel(uint32 major, uint32 minor);
};
void CSystemDetectionHelper::UpdateDxFutureLevel(uint32, uint32) {}
CRenderDevice::CRenderDevice() {}
void CRenderDevice::_SetRenderTarget(uint32 index, CTexture* texture) {
    _SetRenderTarget(index, CreateSurfaceFromTexture(texture, 0));
}
void CRenderDevice::_SetDepthStencil(CTexture* texture) {
    _SetDepthStencil(CreateSurfaceFromTexture(texture, 0));
}
void CRenderDevice::DetectMultiMonitorAndWidescreen(const CPlatformContext&) {}
CRenderDeviceD3D11::CRenderDeviceD3D11() {  // memory is zeroed here
    m_renderStateCache = static_cast<CRenderStateCacheNative*>(calloc(1, 0x10));
}
CRecreatableResource::~CRecreatableResource() {}
void* CRenderCaps::__vecDelDtor(unsigned int) {
    return this;
}
void CRenderCaps::FetchCaps(const CPlatformContext&) {}
CTexture* Device3D::CreateTexture(uint32 width, uint32 height, uint32 mipLevels, SurfaceFormat::Enum format,
                                  bool useAsRenderTarget, bool useAsStaging, MultiSampleType::Enum multiSampleType,
                                  unsigned int multiSampleQuality, bool useAsShaderResource, int unused,
                                  uint32 arraySize, bool useAsUnorderedAccess, uint32, bool) {
    CTexture* texture = new CTexture;
    texture->Initialize(width, height, mipLevels, format, useAsRenderTarget, useAsStaging, multiSampleType,
                        multiSampleQuality, useAsShaderResource, unused, arraySize, useAsUnorderedAccess);
    return texture;
}

// A "file" here is one of these
struct TestFile {
    uint32 m_size, m_levels;
    const uint32* m_pixels;  // of the first level, one after the other
};
namespace DirectX {
struct TestScratch {
    uint64 m_nimages, m_size;
    TexMetadata m_metadata;
    Image* m_image;
};
HRESULT GetMetadataFromDDSMemory(const void* source, uint64, unsigned long, TexMetadata& metadata) {
    const TestFile* file = static_cast<const TestFile*>(source);
    metadata = {file->m_size,           file->m_size, 1, 1, file->m_levels, 0, DXGI_FORMAT_R8G8B8A8_UNORM,
                TEX_DIMENSION_TEXTURE2D};
    return 0;
}
HRESULT LoadFromDDSMemory(const void* source, uint64 size, unsigned long flags, TexMetadata* metadata,
                          ScratchImage& image) {
    TestScratch& scratch = reinterpret_cast<TestScratch&>(image);
    GetMetadataFromDDSMemory(source, size, flags, *metadata);
    scratch.m_nimages = metadata->mipLevels;
    scratch.m_image = static_cast<Image*>(calloc(metadata->mipLevels, sizeof(Image)));
    unsigned char* pixels =
        reinterpret_cast<unsigned char*>(const_cast<uint32*>(static_cast<const TestFile*>(source)->m_pixels));
    for (uint32 i = 0; i < metadata->mipLevels; ++i) {
        const uint64 width = metadata->width >> i;
        scratch.m_image[i] = {width, width, metadata->format, width * 4, width * width * 4, pixels};
        pixels += width * width * 4;
    }
    return 0;
}
const Image* ScratchImage::GetImage(uint64 mip, uint64, uint64) const {
    return reinterpret_cast<const TestScratch*>(this)->m_image + mip;
}
void ScratchImage::Release() {}
}  // namespace DirectX

// ---- the shader framework ----
class CRenderStateManager;
class CRenderStatesStack {
public:
    void Push(uint32 id, const CRenderStateManager& manager);
};
static CRenderStates s_states;
static uint64 s_statesId;
void CRenderStatesStack::Push(uint32, const CRenderStateManager&) {
    CRenderDevice::GetInstance()->_ApplyRenderStates(s_statesId, s_states, 0);
}
void NoRequirements(void*, void*, const unsigned long*, unsigned int) __asm__(
    "?ExtractParameterRequirements@CShaderData@@IEAAXAEAUParameterRequirements@CShaderDataBase@@PEBKI@Z");
void NoRequirements(void*, void*, const unsigned long*, unsigned int) {}
void NoVertexRequirements(void*, const void*,
                          unsigned int) __asm__("?ExtractVertexRequirements@CVertexShaderData@@IEAAXPEBXI@Z");
void NoVertexRequirements(void*, const void*, unsigned int) {}
extern "C" HRESULT NoSignature(const void*, uint64, void**) {
    return -1;
}
extern "C" HRESULT (*s_noSignature)(const void*, uint64, void**) __asm__("__imp_D3DGetInputSignatureBlob");
HRESULT (*s_noSignature)(const void*, uint64, void**) = NoSignature;

struct TestShaderData {
    unsigned char m_data[0x130];
};
void InitializeVertexShader(TestShaderData*, const void*,
                            uint32) __asm__("?Initialize@CVertexShaderData@@QEAAXPEBKI@Z");
void InitializePixelShader(TestShaderData*, const void*, uint32) __asm__("?Initialize@CPixelShaderData@@QEAAXPEBKI@Z");
struct TestSampler {  // CSamplerStateQualityLevel
    void* m_vtable;
    bool m_isLocked;
    void* m_native;
    uint32 m_address[3], m_border, m_filters[3];
    float m_bias, m_minLevel, m_maxLevel;
    uint32 m_anisotropy;
    bool m_compares;
    uint32 m_comparison;
};
void LockSampler(TestSampler*) __asm__("?Lock@CSamplerStateQualityLevel@@UEAAXXZ");
struct TestHandler {
    bool m_isComputeOnly;
    TestShaderData *m_vertex, *m_pixel, *m_compute;
    unsigned char unk_20[0xb0];
};
unsigned int
BeginShaders(const TestHandler*, IDeviceObject&, bool, CRenderStatesStack&, const CRenderStateManager*) __asm__(
    "?Begin@CShaderHandler@@QEBAIAEAVIDeviceObject@Device3D@@_NAEAVCRenderStatesStack@@AEBVCRenderStateManager@@@Z");

struct SSlot {
    uint32 m_offset, m_slot;
};
struct TestProviderInfo {
    struct {
        const SSlot* m_slots;
        uint64 m_count;
    } m_samplers, m_textures, m_readWriteViews;
    uint32 m_constantBufferSlot;
};
uint32
GatherVertex(const TestHandler*, IDeviceObject&, const void* provider, const TestProviderInfo&, void* cache) __asm__(
    "vulkan$??$GatherParameterData@U?$SShaderStatesTraits@UID3D11VertexShader@@$07$0O@$0BA@$0A@H@Device3D@@@"
    "CShaderHandler@@AEBAK"
    "AEAVIDeviceObject@Device3D@@AEBVIShaderParameterProvider@@AEBUSProviderInfo@CShaderDataBase@@AEAV?$"
    "CShaderStatesCache@U?$SSh"
    "aderStatesTraits@UID3D11VertexShader@@$07$0O@$0BA@$0A@H@Device3D@@@2@@Z");
uint32
GatherPixel(const TestHandler*, IDeviceObject&, const void* provider, const TestProviderInfo&, void* cache) __asm__(
    "vulkan$??$GatherParameterData@U?$SShaderStatesTraits@UID3D11PixelShader@@$0BA@$0O@$0BA@$07USPixelShaderExtraData@"
    "Device3D@@@"
    "Device3D@@@CShaderHandler@@AEBAKAEAVIDeviceObject@Device3D@@AEBVIShaderParameterProvider@@AEBUSProviderInfo@"
    "CShaderDataBase@"
    "@AEAV?$CShaderStatesCache@U?$SShaderStatesTraits@UID3D11PixelShader@@$0BA@$0O@$0BA@$07USPixelShaderExtraData@"
    "Device3D@@@Devi"
    "ce3D@@@2@@Z");

uint32
GatherCompute(const TestHandler*, IDeviceObject&, const void* provider, const TestProviderInfo&, void* cache) __asm__(
    "vulkan$??$GatherParameterData@U?$SShaderStatesTraits@UID3D11ComputeShader@@$07$0O@$0BA@$07H@Device3D@@@"
    "CShaderHandler@@AEBAK"
    "AEAVIDeviceObject@Device3D@@AEBVIShaderParameterProvider@@AEBUSProviderInfo@CShaderDataBase@@AEAV?$"
    "CShaderStatesCache@U?$SSh"
    "aderStatesTraits@UID3D11ComputeShader@@$07$0O@$0BA@$07H@Device3D@@@2@@Z");
void InitializeComputeShader(TestShaderData*, const void*,
                             uint32) __asm__("?Initialize@CComputeShaderData@@QEAAXPEBKI@Z");
void BeginComputeShader(const TestHandler*, IDeviceObject&) __asm__(
    "?BeginComputeShader@CShaderHandler@@QEBAXAEAVIDeviceObject@Device3D@@@Z");
void DispatchComputeShader(const TestHandler*, IDeviceObject&, uint32 x, uint32 y, uint32 z) __asm__(
    "?DispatchComputeShader@CShaderHandler@@QEBAXAEAVIDeviceObject@Device3D@@KKK@Z");
class CComputeShaderData;
void GetThreadGroupSize(const CComputeShaderData* shader, uint32 x, uint32 y, uint32 z, uint32& groupsX,
                        uint32& groupsY, uint32& groupsZ) {
    const uint32* size = reinterpret_cast<const uint32*>(shader) + 0xb8 / 4;  // from its reflection
    groupsX = (x + size[0] - 1) / size[0];
    groupsY = (y + size[1] - 1) / size[1];
    groupsZ = (z + size[2] - 1) / size[2];
}

struct TestParameter {  // IShaderParameter: of a texture or of a sampler
    void* const* m_methods;
    CTexture* m_texture;
    void* m_sampler;
};
static void** TextureView(const TestParameter* parameter, void** result) {
    result[0] = parameter->m_texture->GetShaderResourceView();
    return result;
}
static void* SamplerState(const TestParameter* parameter) {
    return parameter->m_sampler;
}
static void** ReadWriteView(const TestParameter* parameter, void** result) {
    result[0] = parameter->m_texture->GetUnorderedAccessView();
    return result;
}
static void* const s_parameterMethods[] = {nullptr, reinterpret_cast<void*>(TextureView),
                                           reinterpret_cast<void*>(SamplerState),
                                           reinterpret_cast<void*>(ReadWriteView)};
class TestConstants : public CConstantBuffer {
public:
    TestConstants(uint32 size) : CConstantBuffer(size) {}
};
struct TestProvider {
    uint32 m_id;
    unsigned char unk_4[5];
    bool m_isDirty;
    CConstantBuffer* m_constants;
    uint64 unk_18;
    TestParameter m_parameter, m_second, m_output;
};
FC4_OFFSET(TestProvider, m_isDirty, 9);
FC4_OFFSET(TestProvider, m_constants, 0x10);

static uint32 s_codeSize;  // of the last one read
static void* Code(const char* name) {
    static unsigned char code[2][1 << 16];
    static int next;
    void* file = fopen(name, "rb");
    if (!file) {
        printf("FAIL: no shader %s\n", name);
        exit(1);
    }
    unsigned char* out = code[next++ & 1];
    s_codeSize = static_cast<uint32>(fread(out, 1, sizeof(code[0]), file));
    return out;
}

// ---- the tests ----
static CTexture* Target(uint32 width, uint32 height, SurfaceFormat::Enum format, uint32 levels = 1,
                        MultiSampleType::Enum samples = MultiSampleType::None) {
    return CreateTexture(width, height, levels, format, true, false, samples, 0, true, 2, 1, false, ~0u, false);
}

static uint32 s_pixels[256 * 256];
static bool Read(CTexture* texture, uint32 level = 0) {  // as the game does: through a staging copy
    CTexture* staging = new CTexture;
    staging->InitializeStagingTexture(texture);
    CRenderDevice::GetInstance()->CopyResource(staging, texture);
    STextureLock lock;
    if (!staging->Lock(lock, level, true))
        return false;
    uint32 width, height;
    staging->GetSize(width, height);
    width >>= level, height >>= level;
    for (uint32 y = 0; y < height; ++y)
        memcpy(&s_pixels[y * width], static_cast<char*>(lock.m_bits) + y * lock.m_pitch, width * 4);
    staging->Unlock(lock, level);
    staging->Release();
    return true;
}

static uint32 Channel(uint32 color, uint32 channel) {
    return color >> channel * 8 & 0xff;
}

struct TextVertex {
    int m_position[4];
    float m_texcoord[2];
    uint32 m_color;
};

static CTexture* DrawFrame() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    IDeviceObject& object = GetDeviceObject();

    TestShaderData* vertexShader = static_cast<TestShaderData*>(calloc(1, sizeof(TestShaderData)));
    TestShaderData* pixelShader = static_cast<TestShaderData*>(calloc(1, sizeof(TestShaderData)));
    void* code = Code("x00000100.vso");
    CDataBlob blob;
    blob.Assign(code, s_codeSize);
    InitializeVertexShader(vertexShader, code, s_codeSize);
    // four integers for the position, which the engine's formats call floats; two floats; a colour. Types and usages
    // are indices into the engine's tables
    const VertexDeclarationElement missing[] = {{0, 16, 1, 0, 8, 0, 0}};
    CHECK(!CreateVertexDeclaration(missing, 1, &blob), "a declaration without what the shader reads");
    const VertexDeclarationElement elements[] = {{0, 0, 3, 0, 0, 0, 0}, {0, 16, 1, 0, 8, 0, 0}, {0, 24, 6, 0, 3, 0, 0}};
    CVertexDeclaration* declaration = CreateVertexDeclaration(elements, 3, &blob);
    CHECK(declaration, "the vertex declaration");
    code = Code("x000009a5.pso");
    InitializePixelShader(pixelShader, code, s_codeSize);
    TestHandler handler = {};
    handler.m_vertex = vertexShader;
    handler.m_pixel = pixelShader;

    uint32 texels[16];
    for (uint32 i = 0; i < 16; ++i)
        texels[i] = i * 17 | (255 - i * 15) << 8 | (i * 73 & 0xff) << 16 | (i & 1 ? 255u : 128u) << 24;
    const TestFile file = {4, 1, texels};
    CTexture* texture = device->CreateTexture(&file, sizeof(file), nullptr, ColorSpace::Linear, 0);
    CHECK(texture, "the texture");
    TestSampler sampler = {};
    sampler.m_address[0] = sampler.m_address[1] = sampler.m_address[2] = 3;
    sampler.m_filters[0] = sampler.m_filters[1] = sampler.m_filters[2] = 1;
    sampler.m_maxLevel = 1000.0f;
    LockSampler(&sampler);
    CHECK(sampler.m_isLocked && sampler.m_native, "the sampler");

    CVertexBuffer* vertices = new (calloc(1, sizeof(CVertexBuffer))) CVertexBuffer;
    vertices->Initialize(3, sizeof(TextVertex), VertexBufferCreationFlag::DYNAMIC);
    TextVertex* v = nullptr;
    CHECK(vertices->Lock(0, 0, reinterpret_cast<void**>(&v), LockType::Discard), "a vertex lock");
    const int corners[3][2] = {{8, 8}, {56, 8}, {8, 56}};
    for (int i = 0; i < 3; ++i) {
        v[i].m_position[0] = corners[i][0];
        v[i].m_position[1] = corners[i][1];
        v[i].m_position[2] = 0;
        v[i].m_position[3] = 1;
        v[i].m_texcoord[0] = i == 1;
        v[i].m_texcoord[1] = i == 2;
        v[i].m_color = 0xffffffff;
    }
    vertices->Unlock();
    CIndexBuffer* indices = new (calloc(1, sizeof(CIndexBuffer))) CIndexBuffer;
    const unsigned short order[4] = {7, 0, 1, 2};
    indices->Initialize(order, sizeof(order), false, IndexBufferCreationFlag::NONE);

    TestProvider provider = {};
    provider.m_constants = new (calloc(1, sizeof(TestConstants))) TestConstants(16);
    float* scale = static_cast<float*>(provider.m_constants->Lock(object));
    scale[0] = scale[1] = 64.0f;
    scale[2] = scale[3] = 1.0f / 64.0f;
    provider.m_constants->Unlock(object);
    provider.m_parameter = {s_parameterMethods, texture, sampler.m_native};
    const SSlot slot = {__builtin_offsetof(TestProvider, m_parameter), 0};
    const TestProviderInfo vertexInfo = {{}, {}, {}, 0}, pixelInfo = {{&slot, 1}, {&slot, 1}, {}, ~0u};

    // no blending, no depth, nothing culled
    s_statesId = 1;
    s_states.m_validStates = CRenderStates::AlphaBlendEnable | CRenderStates::ZEnable | CRenderStates::CullMode;
    s_states.m_colorWriteEnable0 = 0xf;

    CTexture* target = Target(64, 64, SurfaceFormat::R8G8B8A8_UNORM);
    device->_SetRenderTarget(0, target);
    device->_SetDepthStencil(CSmartPtr<CSurface>());
    device->_SetViewport(0, 0, 64, 64);
    device->_SetDepthClipPlanes(0.0f, 1.0f);
    const ndVec4f clear = {0.0f, 0.0f, 1.0f, 1.0f};
    device->_Clear(ClearMode::ColorBuffer, clear, 0.0f, 0);
    CRenderStatesStack stack;
    const auto draw = [&] {
        device->_BeginFrame();
        CRenderStatesDynamicValues values = {};
        CHECK(BeginShaders(&handler, object, false, stack, nullptr) == 1, "CShaderHandler::Begin");
        device->_ApplyRenderStatesDynamicOnly(s_statesId, s_states, values);
        declaration->Set(object);
        vertices->SetStreamSource(object, 0, 0, sizeof(TextVertex));
        indices->SetIndices(object);
        CHECK(GatherVertex(&handler, object, &provider, vertexInfo, nullptr) == 0, "a constant buffer isn't counted");
        CHECK(GatherPixel(&handler, object, &provider, pixelInfo, nullptr) == 2, "a sampler and a texture");
        device->_DrawIndexedPrimitive(PrimitiveType::TriangleList, 0, 0, 3, 1, 1);
        device->_EndFrame();
    };
    draw();
    CHECK(device->GetNumberOfSamples() == 1, "samples");
    CHECK(Read(target), "reading the target");

    // the pixel shader is the root of the texture times the vertices' colour, white; alpha is as it is
    uint32 wrong = 0, drawn = 0;
    for (uint32 y = 0; y < 64; ++y) {
        for (uint32 x = 0; x < 64; ++x) {
            uint32 expected = 0xffff0000;
            const float s = (x + 0.5f - 8) / 48, t = (y + 0.5f - 8) / 48;
            const bool isInside = s >= 0 && t >= 0 && s + t < 1;
            if (isInside)
                expected = texels[static_cast<uint32>(t * 4) * 4 + static_cast<uint32>(s * 4)], ++drawn;
            const uint32 got = s_pixels[y * 64 + x];
            for (uint32 c = 0; c < 4; ++c) {
                const float value = Channel(got, c) / 255.0f;
                const float back = isInside && c < 3 ? value * value : value,
                            off = back * 255.0f - Channel(expected, c);
                if ((off > 1.5f || off < -1.5f) && wrong++ < 4)
                    CHECK(false, "pixel %u %u: %08x for %08x", x, y, got, expected);
            }
        }
    }
    CHECK(!wrong && drawn > 1000, "%u values differ, %u pixels drawn", wrong, drawn);
    printf("a draw through CShaderHandler: %u pixels drawn, all 4096 compared\n", drawn);

    // Against a depth buffer that runs the engine's way, 1 near, where the triangle is. Then without writing, with
    // the depth bound read-only; and inside a scissor rectangle.
    CTexture* depth = Target(64, 64, SurfaceFormat::D24_UNORM_S8_UINT);
    s_states.m_zEnable = s_states.m_zWriteEnable = true;
    const uint32 greater = 5, greaterEqual = 7;
    const struct {
        float m_clear;
        uint32 m_function;
        bool m_isReadOnly, m_hasScissor;
        uint32 m_drawn;
    } passes[] = {{0.0f, greater, false, false, drawn},
                  {0.0f, greaterEqual, true, false, drawn},
                  {1.0f, greater, false, false, 0},
                  {0.0f, greater, false, true, 100}};
    IOcclusionTest* query = CreateOcclusionTest(EOcclusion_Query);
    for (const auto& pass : passes) {
        ++s_statesId;
        s_states.m_zFunc = pass.m_function;
        s_states.m_scissorEnable = pass.m_hasScissor;
        s_states.m_cullBack = pass.m_hasScissor;  // no difference: the corners go round clockwise
        device->_SetScissorRect(10, 10, 20, 20);
        device->_SetDepthStencil(CreateSurfaceFromTexture(depth, 0, pass.m_isReadOnly));
        device->_Clear(pass.m_isReadOnly ? 0 : ClearMode::ZBuffer | ClearMode::StencilBuffer, clear, pass.m_clear, 0);
        query->Begin(object, EOcclusionQuery_Issue);
        draw();
        query->End(object, EOcclusionQuery_Issue);
        uint32 passed = ~0u;
        CHECK(query->GetResult(passed, true) && passed == pass.m_drawn, "%u pixels pass the depth test, not %u", passed,
              pass.m_drawn);
    }
    query->Release();
    device->_SetDepthStencil(CSmartPtr<CSurface>());
    depth->Release();
    printf("depth, read-only depth, scissor and counting: ok\n");
    return target;
}

static void Copies(CTexture* source) {
    CRenderDevice* device = CRenderDevice::GetInstance();
    uint32 before[64 * 64];
    memcpy(before, s_pixels, sizeof(before));
    CTexture* array = CreateTexture(64, 64, 1, SurfaceFormat::R8G8B8A8_UNORM, true, false, MultiSampleType::None, 0,
                                    true, 2, 3, false, ~0u, false);
    device->CopySubResource(array, 0, 2, 0, 0, 0, source, 0, 0);
    CTexture* slice = array->GetTextureSlice(2, true);
    CHECK(Read(slice), "a slice");
    CHECK(!memcmp(before, s_pixels, sizeof(before)), "the slice's contents");
    CHECK(array->GetNbMips() == 1 && array->GetShaderResourceView(), "the array");

    // a rectangle from main memory, then to another place
    uint32 red[4 * 4];
    for (uint32& pixel : red)
        pixel = 0xff0000ff;
    CTexture* small = Target(16, 16, SurfaceFormat::R8G8B8A8_UNORM);
    STextureUpdateDesc to = {}, from = {};
    to.m_useRect = true;
    to.m_rectLeft = to.m_rectTop = 4;
    to.m_rectRight = to.m_rectBottom = 8;
    small->CopyRect(to, red, 0, 0, false, SurfaceFormat::R8G8B8A8_UNORM, 16);
    from = to;
    to.m_useMipLevel = from.m_useMipLevel = true;
    to.m_rectLeft = to.m_rectTop = 12;
    CHECK(Read(small) && s_pixels[4 * 16 + 4] == 0xff0000ff && s_pixels[7 * 16 + 7] == 0xff0000ff &&
              !s_pixels[8 * 16 + 8],
          "CopyRect from memory");
    CTexture* other = Target(16, 16, SurfaceFormat::R8G8B8A8_UNORM);
    other->CopyRect(small, to, from, false);
    CHECK(Read(other) && s_pixels[12 * 16 + 12] == 0xff0000ff && !s_pixels[4 * 16 + 4], "CopyRect from a texture");

    // through a volume
    CTexture* volume = new CTexture;
    volume->InitializeVolumeTexture(8, 8, 4, 1, SurfaceFormat::R8G8B8A8_UNORM, false, true, false);
    STextureLock lock;
    CHECK(volume->Lock(lock, 0, false), "a dynamic volume's lock");
    if (lock.m_bits)
        for (uint32 i = 0; i < 8 * 8 * 4; ++i)
            static_cast<uint32*>(lock.m_bits)[i] = i;
    volume->Unlock(lock, 0);
    uint32 w, h, d;
    volume->GetSize(w, h, d);
    CHECK(w == 8 && h == 8 && d == 4, "the volume's size");
    device->CopySubResource(small, 0, 0, 0, 0, 0, volume, 0, 2);
    CHECK(Read(small) && s_pixels[0] == 128 && s_pixels[7 * 16 + 7] == 191, "a volume's slice: %u", s_pixels[0]);

    // streaming
    static uint32 levels[2][32 * 32 + 16 * 16 + 8 * 8 + 4 * 4];
    for (uint32 i = 0; i < 32 * 32; ++i)
        levels[1][i] = 0x01000000 + i;
    for (uint32 i = 0; i < 16 * 16 + 8 * 8 + 4 * 4; ++i)
        levels[0][i] = i;
    const TestFile file = {16, 3, levels[0]}, top = {32, 1, levels[1]};
    CTexture* streamed = device->CreateTexture(&file, 0, nullptr, ColorSpace::Linear, 0);
    CHECK(streamed && !streamed->AddTopMip(&file, 0, nullptr, ColorSpace::Linear), "a level of the wrong size");
    CHECK(streamed->GetShaderResourceView(), "its view");
    CHECK(streamed->AddTopMip(&top, 0, nullptr, ColorSpace::Linear) && streamed->GetNbMips() == 4, "AddTopMip");
    CHECK(Read(streamed) && !memcmp(s_pixels, levels[1], 32 * 32 * 4), "the new level");
    CHECK(Read(streamed, 2) && s_pixels[0] == 256 && s_pixels[63] == 319, "an old level: %u", s_pixels[0]);
    CTexture* skipped = device->CreateTexture(&file, 0, nullptr, ColorSpace::sRGB, 5);
    CHECK(skipped && skipped->GetNbMips() == 3 && skipped->GetFormat() == SurfaceFormat::R8G8B8A8_UNORM_SRGB,
          "the last three levels stay");
    CTexture* const used[] = {array, slice, small, other, volume, streamed, skipped};
    for (CTexture* texture : used)
        texture->Release();
    printf("copies, a volume and streaming: ok\n");
}

// Two of the game's compute shaders: one fills a volume with its own coordinates, the other packs two into one.
static void Compute() {
    CRenderDevice* device = CRenderDevice::GetInstance();
    IDeviceObject& object = GetDeviceObject();
    const uint32 size = 32;
    CTexture* volumes[2];
    for (CTexture*& volume : volumes) {
        volume = new CTexture;
        volume->InitializeVolumeTexture(size, size, size, 1, SurfaceFormat::R8G8B8A8_UNORM, false, false, true);
    }
    const SSlot inputs[] = {{__builtin_offsetof(TestProvider, m_parameter), 0},
                            {__builtin_offsetof(TestProvider, m_second), 1}},
                output = {__builtin_offsetof(TestProvider, m_output), 0};
    const char* const names[] = {"x000000e1.cso", "x000000d8.cso"};
    const uint32 groups[2][3] = {{4, 4, 4}, {16, 16, 1}};
    for (uint32 i = 0; i < 2; ++i) {
        TestShaderData* shader = static_cast<TestShaderData*>(calloc(1, sizeof(TestShaderData)));
        const void* code = Code(names[i]);
        InitializeComputeShader(shader, code, s_codeSize);
        memcpy(shader->m_data + 0xb8, groups[i], sizeof(groups[i]));
        TestHandler handler = {};
        handler.m_compute = shader;
        TestProvider provider = {};
        provider.m_parameter = provider.m_second = {s_parameterMethods, volumes[0], nullptr};
        provider.m_output = {s_parameterMethods, volumes[i], nullptr};
        const TestProviderInfo info = {{}, {inputs, i * 2}, {&output, 1}, ~0u};
        BeginComputeShader(&handler, object);
        CHECK(GatherCompute(&handler, object, &provider, info, nullptr) == i * 2 + 1,
              "what the shader reads and writes");
        DispatchComputeShader(&handler, object, size, size, size);
        static_cast<CRenderDeviceD3D11*>(device)->_EndComputeShader();
    }
    CTexture* slice = Target(size, size, SurfaceFormat::R8G8B8A8_UNORM);
    device->CopySubResource(slice, 0, 0, 0, 0, 0, volumes[1], 0, 5);
    CHECK(Read(slice), "reading a slice");
    uint32 wrong = 0;
    for (uint32 y = 0; y < size; ++y) {
        for (uint32 x = 0; x < size; ++x) {
            const uint32 expected[4] = {x, y, 5, x};
            for (uint32 c = 0; c < 4; ++c) {
                const float off = Channel(s_pixels[y * size + x], c) - expected[c] / 31.0f * 255.0f;
                wrong += off > 1.01f || off < -1.01f;
            }
        }
    }
    CHECK(!wrong, "%u values of the volume differ, e.g. %08x", wrong, s_pixels[33]);
    slice->Release();
    volumes[0]->Release();
    volumes[1]->Release();
    printf("two compute shaders through CShaderHandler: ok\n");
}

static void Multisampling() {
    CRenderDevice* device = CRenderDevice::GetInstance();
    CTexture* target = Target(16, 16, SurfaceFormat::R8G8B8A8_UNORM, 1, MultiSampleType::Samples4);
    CTexture* resolved = Target(16, 16, SurfaceFormat::R8G8B8A8_UNORM);
    CTexture* depth = Target(16, 16, SurfaceFormat::D24_UNORM_S8_UINT, 1, MultiSampleType::Samples4);
    device->_SetRenderTarget(0, target);
    device->_SetDepthStencil(depth);
    device->_SetViewport(0, 0, 16, 16);
    const ndVec4f clear = {1.0f, 0.0f, 0.0f, 1.0f};
    device->_Clear(ClearMode::ColorBuffer | ClearMode::ZBuffer | ClearMode::StencilBuffer, clear, 0.0f, 0);
    device->_BeginFrame();
    CHECK(device->GetNumberOfSamples() == 4, "samples: %u", device->GetNumberOfSamples());
    device->_ResolveColor(resolved, 0, false);
    device->_EndFrame();
    CHECK(Read(resolved) && s_pixels[0] == 0xff0000ff && s_pixels[255] == 0xff0000ff, "resolved: %08x", s_pixels[0]);
    CHECK(depth->GetShaderResourceView() && depth->GetDepthStencilReadOnlyView(), "depth views");
    device->_SetRenderTarget(0, CSmartPtr<CSurface>());
    device->_SetDepthStencil(CSmartPtr<CSurface>());
    CTexture* const used[] = {target, resolved, depth};
    for (CTexture* texture : used)
        texture->Release();
    printf("multisampling: ok\n");
}

static void Buffers() {
    CRenderDevice* device = CRenderDevice::GetInstance();
    uint32 numbers[64];
    for (uint32 i = 0; i < 64; ++i)
        numbers[i] = i * i;
    CStructuredBufferTypeless buffer, copy, dynamic;
    buffer.Initialize(16, 16, numbers, StructuredBufferCreationType::COUNTER);
    copy.Initialize(16, 16, nullptr, StructuredBufferCreationType::RAW);
    dynamic.Initialize(16, 16, nullptr, StructuredBufferCreationType::DYNAMIC);
    CHECK(buffer.m_unorderedAccessView && buffer.m_shaderResourceView && dynamic.m_shaderResourceView &&
              !dynamic.m_unorderedAccessView,
          "views");
    device->Copy(&copy, &buffer);
    const uint32 word = 77;
    device->UpdateSubResource(&copy, 4, &word, 4);
    uint32* data = nullptr;
    CHECK(copy.Lock(1, 1, reinterpret_cast<void**>(&data), LockType::ReadOnly) && data[0] == 16, "a structured buffer");
    CHECK(data && data[-4] == 0 && data[-3] == 77 && data[-2] == 4, "UpdateSubResource");
    copy.Unlock();
    CHECK(copy.Lock(0, 16, reinterpret_cast<void**>(&data), LockType::Normal), "Normal");
    for (uint32 i = 0; i < 64; ++i)
        data[i] = 1000 + i;
    copy.Unlock();
    CHECK(copy.CopyResource() && copy.Map(0, reinterpret_cast<void**>(&data), LockType::ReadOnly) && data[63] == 1063,
          "Map after CopyResource");
    copy.UnMap();
    CHECK(dynamic.Lock(0, 16, reinterpret_cast<void**>(&data), LockType::Discard), "Discard");

    CVertexBuffer* vertices = new (calloc(1, sizeof(CVertexBuffer))) CVertexBuffer;
    vertices->Initialize(numbers, sizeof(numbers), false, VertexBufferCreationFlag::TBUFFER);
    CHECK(vertices->m_shaderResourceViews[0] && vertices->m_shaderResourceViews[7], "a vertex buffer's views");
    CHECK(vertices->Lock(8, 4, reinterpret_cast<void**>(&data), LockType::ReadOnly) && data[0] == 4,
          "reading vertices");
    vertices->Unlock();
    CIndexBuffer* indices = new (calloc(1, sizeof(CIndexBuffer))) CIndexBuffer;
    indices->Initialize(numbers, sizeof(numbers), false, IndexBufferCreationFlag::TBUFFER_RAW);
    CHECK(indices->m_shaderResourceView && indices->m_indexCount == 128, "an index buffer");
    CHECK(indices->Lock(12, 4, reinterpret_cast<void**>(&data), LockType::ReadOnly) && data[0] == 9, "reading indices");
    indices->Unlock();
    printf("buffers: ok\n");
}

static void Queries() {
    CRenderDevice* device = CRenderDevice::GetInstance();
    IDeviceObject& object = GetDeviceObject();
    CTexture* target = Target(16, 16, SurfaceFormat::R8G8B8A8_UNORM);
    device->_SetRenderTarget(0, target);
    device->_BeginFrame();
    IOcclusionTest* query = CreateOcclusionTest(EOcclusion_Query);
    CHECK(query, "a query");
    uint32 pixels = 5;
    CHECK(!query->GetResult(pixels, false) && pixels == 0, "nothing was asked");
    for (int i = 0; i < 2; ++i) {  // the first result is never read
        CHECK(query->Begin(object, EOcclusionQuery_Issue), "Begin");
        query->End(object, EOcclusionQuery_Issue);
    }
    CHECK(query->Begin(object, EOcclusionQuery_Use), "drawn until it is known");
    pixels = 5;
    CHECK(query->GetResult(pixels, true) && pixels == 0, "nothing was drawn: %u", pixels);
    query->Release();
    device->_EndFrame();
    device->_SetRenderTarget(0, CSmartPtr<CSurface>());
    target->Release();
    printf("queries: ok\n");
}

static void Window() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    for (uint32 i = 0; i < 6; ++i) {
        if (i == 3) {  // a new resolution
            s_width = 160;
            device->ResetDevice();
        }
        CSmartPtr<CSurface> surface = device->GetSwapChainSurface(0);
        CHECK(surface.Get(), "the back buffer");
        uint32 width = 0, height = 0;
        surface->GetSize(reinterpret_cast<unsigned int&>(width), reinterpret_cast<unsigned int&>(height));
        CHECK(width == (i > 3 ? 160u : 128u) && height == 96, "its size in frame %u: %u x %u", i, width, height);
        device->_SetRenderTarget(0, surface);
        const ndVec4f clear = {i * 0.2f, 0.5f, 0.0f, 1.0f};
        device->_Clear(ClearMode::ColorBuffer, clear, 0.0f, 0);
        device->_BeginFrame();
        device->_EndFrame();
        const SFlipParams params = {0, i & 1, 0};
        device->Flip(params);
        CHECK(GfxVk_LastPresented() && device->GetReadyLevel() == EReadyLevel_Ready, "frame %u", i);
    }
    printf("six frames in a window, at two sizes: ok\n");
}

// What the game does when a quality level or the menu asks for NVIDIA's effects.
extern "C" void TestOriginalQuality(CRenderConfig* config) {
    config->m_ssaoLevel = 6;
    config->m_godRaysLevel = config->m_furLevel = 2;
    config->m_enableNvidiaPCSS = true;
}
void UpdateQuality(CRenderConfig* config) __asm__("vulkan$?UpdateCurrentQualityNoCallback@CRenderConfig@@QEAAXXZ");

static void Effects() {
    CRenderConfig* config = CRenderConfig::GetInstance();
    for (uint32 mode = 0; mode <= 6; ++mode) {
        config->m_antiAliasingMode = mode;
        UpdateQuality(config);
        CHECK(config->m_antiAliasingMode == (mode > 4 ? mode - 4 : mode), "anti-aliasing %u became %u", mode,
              config->m_antiAliasingMode);
        CHECK(config->m_ssaoLevel == 2 && config->m_godRaysLevel == 1 && config->m_furLevel == 1 &&
                  !config->m_enableNvidiaPCSS,
              "one of NVIDIA's effects is left");
    }
    config->m_antiAliasingMode = 0;
    printf("the game's own effects instead of NVIDIA's: ok\n");
}

static void TakeMessages() {
    uint64 message[8];
    for (int i = 0; i < 20; ++i, Sleep(5))
        while (PeekMessageA(message, nullptr, 0, 0, 1))
            DispatchMessageA(message);
}

static void Frame() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    WaitForFrameStart();
    EnhancedReflexHandOver();
    device->_BeginFrame();
    device->GetSwapChainSurface(0);
    EnhancedReflexMarker(kReflexRenderSubmitStart);
    device->_EndFrame();
    device->Flip(SFlipParams{0, 0, 0});
}

static double SecondsFor(int frames) {
    const long long start = PerformanceTicks();
    for (int i = 0; i < frames; ++i)
        Frame();
    return double(PerformanceTicks() - start) / PerformanceFrequency();
}

// The engine thread's wait, the limits, full screen and Reflex: enhanced/present and enhanced/framepacing over Vulkan.
static void Presentation(HWND window) {
    g_settings.max_fps_unfocused = 0;
    g_settings.max_fps = 0;
    SecondsFor(5);
    g_settings.max_fps = 50;
    Frame();
    const double limited = SecondsFor(50);
    CHECK(limited > 0.98, "50 frames take %f s at 50 fps", limited);
    g_settings.max_fps = 0;
    for (int vsync = 1; vsync >= 0; --vsync) {
        g_settings.vsync = vsync;
        Frame();
        Frame();
        CHECK((gfxVk.swap.presentMode == VK_PRESENT_MODE_FIFO_KHR) == (vsync == 1), "present mode %d with vsync %d",
              gfxVk.swap.presentMode, vsync);
    }

    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    SetForegroundWindow(window);
    TakeMessages();
    RECT before, now;
    GetClientRect(window, &before);
    const bool inFront = GetForegroundWindow() == window;
    CHECK(inFront, "the window isn't in front");
    const long long altHeld = 1 << 29;
    for (int i = 0; i < 4; ++i) {
        SendMessageA(window, 0x104 /* WM_SYSKEYDOWN */, 0x0D, altHeld);
        TakeMessages();
        CHECK(device->m_isInFullscreen == !(i & 1) && PresentIsExclusive() == !(i & 1), "Alt+Enter, time %d", i + 1);
        Frame();
        Frame();
        GetClientRect(window, &now);
        CHECK(GfxVk_LastPresented() && int(gfxVk.swap.extent.width) == now.right &&
                  int(gfxVk.swap.extent.height) == now.bottom,
              "%u x %u is shown in a window of %d x %d", gfxVk.swap.extent.width, gfxVk.swap.extent.height, now.right,
              now.bottom);
        CHECK(i & 1 ? now.right == before.right : now.right > before.right, "the window's width is %d after %d",
              now.right, i + 1);
    }

    static int modes, sleeps;
    static struct {
        EReflexMarker marker;
        unsigned long long frame;
    } marks[64];
    static uint32 count;
    g_settings.reflex = 2;
    EnhancedReflexInitialize(ReflexDriver{[](bool on, bool boost) {
                                              modes += on && boost;
                                              return 0;
                                          },
                                          [] { ++sleeps; },
                                          [](EReflexMarker marker, unsigned long long frame) {
                                              if (count < 64)
                                                  marks[count++] = {marker, frame};
                                          }});
    Frame();
    count = sleeps = 0;
    Frame();
    static const EReflexMarker expected[] = {kReflexSimulationStart, kReflexSimulationEnd, kReflexRenderSubmitStart,
                                             kReflexRenderSubmitEnd, kReflexPresentStart,  kReflexPresentEnd};
    CHECK(modes && sleeps == 1 && count == 6, "Reflex: %d modes, %d sleeps, %u markers", modes, sleeps, count);
    for (uint32 i = 0; i < 6; ++i)
        CHECK(marks[i].marker == expected[i] && marks[i].frame == marks[0].frame && marks[i].frame,
              "marker %u is %d for frame %llu", i, marks[i].marker, marks[i].frame);
    CHECK(gfxVk.presentFrame == marks[0].frame, "the present is of frame %llu", gfxVk.presentFrame);
    printf("frame limits, vsync, Alt+Enter and Reflex's markers: ok\n");
}

struct Replacement {
    unsigned char* m_function;
    const void* m_with;
};
extern "C" const Replacement test_replaced[];

// Where it happened, for engine_test/link.map, instead of a debugger that waits for someone
static long Crashed(void** pointers) {
    const uint32* record = static_cast<const uint32*>(pointers[0]);
    const uint64* registers = reinterpret_cast<const uint64*>(static_cast<const unsigned char*>(pointers[1]) + 0x78);
    printf("FAIL: exception %08x at %llx, address %llx. On the stack:", record[0], registers[16],
           reinterpret_cast<const uint64*>(record)[5]);
    const uint64 base = reinterpret_cast<uint64>(GetModuleHandleA(nullptr));
    const uint64* stack = reinterpret_cast<const uint64*>(registers[4]);
    for (int i = 0, shown = 0; i < 400 && shown < 16; ++i)
        if (stack[i] > base && stack[i] - base < 0x400000)
            printf(" %llx", stack[i]), ++shown;
    printf(" [%s]\n", gfxVk.error);
    fflush(nullptr);
    exit(2);
    return 0;
}

extern "C" void TestMain() {
    SetUnhandledExceptionFilter(Crashed);
    setvbuf(static_cast<char*>(__iob_func()) + 0x30, nullptr, 4, 0);  // stdout, not buffered
    int patched = 0;
    for (const Replacement* i = test_replaced; i->m_function; ++i, ++patched) {
        unsigned long old;
        VirtualProtect(i->m_function, 5, 0x40, &old);
        i->m_function[0] = 0xe9;
        *reinterpret_cast<int __unaligned*>(i->m_function + 1) =
            static_cast<int>(static_cast<const unsigned char*>(i->m_with) - (i->m_function + 5));
    }
    printf("%d functions of src/ replaced\n", patched);
    CRenderConfig* config = static_cast<CRenderConfig*>(calloc(1, 0x1000));
    TestConfig::Set(config);
    s_stats = calloc(1, 0x1000);
    CPlatformContext context = {};
    context.m_hWnd = static_cast<HWND>(
        CreateWindowExA(0, "STATIC", "test", 0x10000000, 0, 0, 400, 300, nullptr, nullptr, nullptr, nullptr));
    context.m_viewWindow = context.m_hWnd;
    CreateAndInitialize(s_width, s_height, context, 60, MultiSampleType::None, 0);
    CRenderDevice::GetInstance()->m_constantBufferPool = static_cast<CConstantBufferPool*>(calloc(1, 0x100));
    CRenderDevice::SetDeviceAccess(RTBlock::Free, RTBlock::Render);  // as the render thread does
    CTexture* drawn = DrawFrame();
    Copies(drawn);
    Compute();
    Multisampling();
    Buffers();
    Queries();
    Effects();
    Window();
    Presentation(context.m_hWnd);
    drawn->Release();
    CRenderDevice::GetInstance()->Release();
    printf(s_failures ? "%d FAILED\n" : "ok\n", s_failures);
    fflush(nullptr);
    exit(s_failures ? 1 : 0);
}
