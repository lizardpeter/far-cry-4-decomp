// The engine's buffers over Vulkan: CVertexBuffer, CIndexBuffer, CStructuredBufferTypeless, CConstantBuffer, and
// CVertexDeclaration, which says what is in the first.
//
// Direct3D's version keeps a second copy of every buffer in main memory for the few that are read back. Here that copy
// is made when one is asked for.
#include "code/graphicstoolbox/datablob.h"
#include "code/graphicstoolbox/device3d/constantbuffer.h"
#include "code/graphicstoolbox/device3d/indexbuffer.h"
#include "code/graphicstoolbox/device3d/structuredbuffer.h"
#include "code/graphicstoolbox/device3d/vertexbuffer.h"
#include "code/graphicstoolbox/device3d/vertexdeclaration.h"
#include "vulkan/engine/engine.h"
#include "vulkan/shader_convert.h"

using namespace Device3D;

class CVertexBufferVulkan : public CVertexBuffer {
public:
    void Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, VertexBufferCreationFlag::Enum flags) FC4_VULKAN(
        "?Initialize@CVertexBuffer@Device3D@@AEAAXPEBUD3D11_SUBRESOURCE_DATA@@KW4Enum@VertexBufferCreationFlag@@@Z");
    bool Lock(uint32 offset, uint32 size, void** data, LockType::Enum lockType)
        FC4_VULKAN("?Lock@CVertexBuffer@Device3D@@QEAA_NKKPEAPEAXW4Enum@LockType@2@@Z");
    void Unlock() FC4_VULKAN("?Unlock@CVertexBuffer@Device3D@@QEAAXXZ");
    void SetStreamSource(IDeviceObject& device, uint32 stream, uint32 offset, uint32 stride)
        FC4_VULKAN("?SetStreamSource@CVertexBuffer@Device3D@@QEAAXAEAVIDeviceObject@2@KKK@Z");
};

class CIndexBufferVulkan : public CIndexBuffer {
public:
    void Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size, IndexBufferCreationFlag::Enum flags) FC4_VULKAN(
        "?Initialize@CIndexBuffer@Device3D@@AEAAXPEBUD3D11_SUBRESOURCE_DATA@@KW4Enum@IndexBufferCreationFlag@@@Z");
    bool Lock(uint32 offset, uint32 size, void** data, LockType::Enum lockType)
        FC4_VULKAN("?Lock@CIndexBuffer@Device3D@@QEAA_NKKPEAPEAXW4Enum@LockType@2@@Z");
    void Unlock() FC4_VULKAN("?Unlock@CIndexBuffer@Device3D@@QEAAXXZ");
    void SetIndices(IDeviceObject& device) FC4_VULKAN("?SetIndices@CIndexBuffer@Device3D@@QEAAXAEAVIDeviceObject@2@@Z");
};

class CStructuredBufferVulkan : public CStructuredBufferTypeless {
public:
    void Initialize(uint32 elementCount, uint32 elementSize, void* data,
                    StructuredBufferCreationType::Enum creationType)
        FC4_VULKAN(
            "?Initialize@CStructuredBufferTypeless@Device3D@@QEAAXKKPEAXW4Enum@StructuredBufferCreationType@2@@Z");
    bool Lock(uint32 firstElement, uint32 elementCount, void** data, LockType::Enum lockType)
        FC4_VULKAN("?Lock@CStructuredBufferTypeless@Device3D@@QEAA_NKKPEAPEAXW4Enum@LockType@2@@Z");
    void Unlock() FC4_VULKAN("?Unlock@CStructuredBufferTypeless@Device3D@@QEAAXXZ");
    bool Map(uint32 firstElement, void** data, LockType::Enum lockType)
        FC4_VULKAN("?Map@CStructuredBufferTypeless@Device3D@@QEAA_NKPEAPEAXW4Enum@LockType@2@@Z");
    bool CopyResource() FC4_VULKAN("?CopyResource@CStructuredBufferTypeless@Device3D@@QEAA_NXZ");
};

class CConstantBufferVulkan : public CConstantBuffer {
public:
    // The constructor, 180120130: CConstantBuffer's fields are plain
    static CConstantBuffer* Construct(CConstantBuffer* buffer, uint32 size) FC4_VULKAN("??0CConstantBuffer@@IEAA@K@Z");
    void* Lock(IDeviceObject& device) FC4_VULKAN("?Lock@CConstantBuffer@@QEAAPEAXAEAVIDeviceObject@Device3D@@@Z");
    void Unlock(IDeviceObject& device) FC4_VULKAN("?Unlock@CConstantBuffer@@QEAAXAEAVIDeviceObject@Device3D@@@Z");
};

class CVertexDeclarationVulkan : public CVertexDeclaration {
public:
    void InitializeLayout(const VertexDeclarationElement* const elements, uint32 count, const CDataBlob* shader)
        FC4_VULKAN("?Initialize@CVertexDeclaration@Device3D@@UEAAXQEBUVertexDeclarationElement@2@KPEBVCDataBlob@@@Z");
    void SetLayout(IDeviceObject& device) FC4_VULKAN("?Set@CVertexDeclaration@Device3D@@UEAAXAEAVIDeviceObject@2@@Z");
};

// ---- shared ----
void VulkanWait(u64 point) {
    if (!point || GfxVk_PointReached(point))
        return;
    if (!GfxVk_PointSent(point))
        g_vulkan->Submit();
    GfxVk_WaitForPoint(point);
}

void VulkanWriteBuffer(GfxBufferObject* to, uint32 offset, const void* data, uint32 size) {
    if (!to || !size || offset >= to->size)
        return;
    if (size > to->size - offset)
        size = to->size - offset;
    if (to->dynamic) {
        memcpy(static_cast<char*>(GfxBufferObject_Map(to, !offset && size == to->size)) + offset, data, size);
        return;
    }
    GfxVkUpload upload;
    if (!GfxVkUpload_Alloc((size + 3) & ~3u, 4, &upload))
        return VulkanLogError("a buffer's new contents");
    memcpy(upload.data, data, size);
    GfxVkBuffer from = {};
    from.buffer = upload.buffer;
    const VkBufferCopy part = {upload.offset, offset, size};
    g_vulkan->device.CopyBuffer(GfxBufferObject_Use(to), &from, &part);
}

void VulkanCopyBuffer(GfxBufferObject* to, uint32 toOffset, GfxBufferObject* from, uint32 fromOffset, uint32 size) {
    if (!to || !from || toOffset >= to->size || fromOffset >= from->size)
        return;
    size = size < from->size - fromOffset ? size : from->size - fromOffset;
    size = size < to->size - toOffset ? size : to->size - toOffset;
    const VkBufferCopy part = {fromOffset, toOffset, size};
    g_vulkan->device.CopyBuffer(GfxBufferObject_Use(to), GfxBufferObject_Use(from), &part);
}

static bool CopyForReading(ID3D11Buffer*& readBack, ID3D11Buffer* buffer) {
    GfxBufferObject* from = VulkanObject<GfxBufferObject>(buffer);
    if (!from)
        return false;
    if (!readBack)
        readBack = EngineObject<ID3D11Buffer>(GfxReadBackObject_Create((from->size + 3) & ~3u));
    GfxReadBackObject* to = VulkanObject<GfxReadBackObject>(readBack);
    if (!to) {
        VulkanLogError("memory to read a buffer through");
        return false;
    }
    const VkBufferCopy part = {0, 0, from->size};
    g_vulkan->device.CopyBuffer(&to->buffer, GfxBufferObject_Use(from), &part);
    to->point = GfxVk_Point();
    return true;
}

static void* Read(ID3D11Buffer* readBack) {
    GfxReadBackObject* memory = VulkanObject<GfxReadBackObject>(readBack);
    if (!memory)
        return nullptr;
    VulkanWait(memory->point);
    return memory->buffer.allocation.mapped;
}

static void* Write(ID3D11Buffer* buffer, LockType::Enum lockType) {
    GfxBufferObject* object = VulkanObject<GfxBufferObject>(buffer);
    void* data = object ? GfxBufferObject_Map(object, lockType == LockType::Discard) : nullptr;
    if (!data)
        VulkanLogError("a lock");
    return data;
}

static ID3D11ShaderResourceView* View(ID3D11Buffer* buffer, DXGI_FORMAT texels, uint32 size) {
    GfxViewObject* view =
        GfxViewObject_CreateBuffer(VulkanObject<GfxBufferObject>(buffer),
                                   texels ? GfxVkFormat_FromDxgi(texels) : VK_FORMAT_UNDEFINED, 0, size, false);
    if (!view)
        VulkanLogError("a buffer's view");
    return EngineObject<ID3D11ShaderResourceView>(view);
}

// ---- vertex buffers ----
// 18017E1A0
void CVertexBufferVulkan::Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size,
                                     VertexBufferCreationFlag::Enum flags) {
    m_size = size;
    m_isDynamic = (flags & VertexBufferCreationFlag::DYNAMIC) != 0;
    m_stagingBuffer = nullptr;
    GfxBufferObject* buffer = GfxBufferObject_Create(size, m_isDynamic, data ? data->pSysMem : nullptr);
    m_vertexBuffer = EngineObject<ID3D11Buffer>(buffer);
    if (!buffer)
        return VulkanLogError("a vertex buffer");
    if (!(flags & VertexBufferCreationFlag::TBUFFER))
        return;
    if ((flags & VertexBufferCreationFlag::TBUFFER_RAW) == VertexBufferCreationFlag::TBUFFER_RAW) {
        m_shaderResourceViews[0] = View(m_vertexBuffer, DXGI_FORMAT_UNKNOWN, size & ~3u);
        return;
    }
    // CreateViews, 18017B780: the formats a vertex can have, in the order shaders pick them
    static const struct {
        DXGI_FORMAT m_format;
        uint32 m_size;
    } formats[] = {
        {DXGI_FORMAT_R16G16_SINT, 4},        {DXGI_FORMAT_R16G16B16A16_SINT, 8},   {DXGI_FORMAT_R8G8B8A8_UNORM, 4},
        {DXGI_FORMAT_R16G16B16A16_SNORM, 8}, {DXGI_FORMAT_R32G32B32A32_FLOAT, 16}, {DXGI_FORMAT_R16G16_SNORM, 4},
        {DXGI_FORMAT_R16G16B16A16_FLOAT, 8}, {DXGI_FORMAT_R16G16_FLOAT, 4},
    };
    for (int i = 0; i < 8; ++i)
        m_shaderResourceViews[i] =
            View(m_vertexBuffer, formats[i].m_format, size / formats[i].m_size * formats[i].m_size);
}

// 180188BD0
bool CVertexBufferVulkan::Lock(uint32 offset, uint32, void** data, LockType::Enum lockType) {
    m_lockType = lockType;
    void* contents = nullptr;
    switch (lockType) {
    case LockType::Normal:
        m_lockedData.Resize(m_size);
        contents = m_lockedData.Begin();
        break;
    case LockType::ReadOnly:
        if (CopyForReading(m_stagingBuffer, m_vertexBuffer))
            contents = Read(m_stagingBuffer);
        break;
    case LockType::Discard:
    case LockType::NoOverwrite:
        contents = Write(m_vertexBuffer, lockType);
        break;
    default:
        break;
    }
    *data = contents ? static_cast<char*>(contents) + offset : nullptr;
    return contents != nullptr;
}

// 180188D10
void CVertexBufferVulkan::Unlock() {
    if (m_lockType == LockType::Normal) {
        VulkanWriteBuffer(VulkanObject<GfxBufferObject>(m_vertexBuffer), 0, m_lockedData.Begin(), m_lockedData.Size());
        m_lockedData.Resize(0);
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}

// 18017BA50
void CVertexBufferVulkan::SetStreamSource(IDeviceObject&, uint32 stream, uint32 offset, uint32 stride) {
    g_vulkan->SetVertexBuffer(stream, VulkanObject<GfxBufferObject>(m_vertexBuffer), offset, stride);
}

// ---- index buffers ----
// 18017D9A0
void CIndexBufferVulkan::Initialize(const D3D11_SUBRESOURCE_DATA* data, uint32 size,
                                    IndexBufferCreationFlag::Enum flags) {
    m_stagingBuffer = nullptr;
    GfxBufferObject* buffer =
        GfxBufferObject_Create(size, (flags & IndexBufferCreationFlag::DYNAMIC) != 0, data ? data->pSysMem : nullptr);
    m_indexBuffer = EngineObject<ID3D11Buffer>(buffer);
    m_indexCount = buffer ? size / 2 : 0;
    if (!buffer)
        return VulkanLogError("an index buffer");
    if ((flags & IndexBufferCreationFlag::TBUFFER_RAW) == IndexBufferCreationFlag::TBUFFER_RAW)
        m_shaderResourceView = View(m_indexBuffer, DXGI_FORMAT_UNKNOWN, size & ~3u);
}

// 180188470
bool CIndexBufferVulkan::Lock(uint32 offset, uint32, void** data, LockType::Enum lockType) {
    *data = nullptr;
    void* contents = nullptr;
    if (lockType == LockType::Normal) {
        m_lockedData.Resize(static_cast<uint64>(m_indexCount) * 2);
        contents = m_lockedData.Begin();
    } else if (lockType == LockType::ReadOnly && CopyForReading(m_stagingBuffer, m_indexBuffer)) {
        contents = Read(m_stagingBuffer);
    }
    if (!contents)
        return false;
    *data = static_cast<char*>(contents) + offset;
    m_lockType = lockType;
    return true;
}

// 1801885B0
void CIndexBufferVulkan::Unlock() {
    if (m_lockType == LockType::Normal) {
        VulkanWriteBuffer(VulkanObject<GfxBufferObject>(m_indexBuffer), 0, m_lockedData.Begin(), m_lockedData.Size());
        m_lockedData.Resize(0);
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}

// 18017A240
void CIndexBufferVulkan::SetIndices(IDeviceObject&) {
    g_vulkan->SetIndexBuffer(VulkanObject<GfxBufferObject>(m_indexBuffer));
}

// ---- structured buffers ----
// 18017A790
void CStructuredBufferVulkan::Initialize(uint32 elementCount, uint32 elementSize, void* data,
                                         StructuredBufferCreationType::Enum creationType) {
    m_elementCount = elementCount;
    m_creationType = creationType;
    const bool isArguments = (creationType & StructuredBufferCreationType::INDIRECT_ARGUMENTS) ==
                             StructuredBufferCreationType::INDIRECT_ARGUMENTS;
    const bool isRaw = (creationType & StructuredBufferCreationType::RAW) == StructuredBufferCreationType::RAW;
    if (isArguments && elementSize != 4)
        return;
    m_elementSize = elementSize;
    m_size = elementCount * elementSize;
    GfxBufferObject* buffer =
        GfxBufferObject_Create(m_size, creationType == StructuredBufferCreationType::DYNAMIC, data);
    m_buffer = EngineObject<ID3D11Buffer>(buffer);
    if (!buffer)
        return VulkanLogError("a structured buffer");
    // Arguments are read as texels, which shaders declare; the others as they are
    const VkFormat texels = isArguments && !isRaw ? VK_FORMAT_R32_UINT : VK_FORMAT_UNDEFINED;
    const uint32 size = m_size & ~3u;
    if (creationType & StructuredBufferCreationType::UNORDERED_ACCESS) {
        const bool counts =
            !isArguments && !isRaw &&
            (creationType & StructuredBufferCreationType::COUNTER) == StructuredBufferCreationType::COUNTER;
        m_unorderedAccessView =
            EngineObject<ID3D11UnorderedAccessView>(GfxViewObject_CreateBuffer(buffer, texels, 0, size, counts));
    }
    m_shaderResourceView =
        EngineObject<ID3D11ShaderResourceView>(GfxViewObject_CreateBuffer(buffer, texels, 0, size, false));
}

// 18017AB60
bool CStructuredBufferVulkan::CopyResource() {
    return CopyForReading(m_stagingBuffer, m_buffer);
}

// 18017ABA0
bool CStructuredBufferVulkan::Map(uint32 firstElement, void** data, LockType::Enum lockType) {
    m_lockType = lockType;
    void* contents = nullptr;
    if (lockType == LockType::ReadOnly)
        contents = Read(m_stagingBuffer);
    else if (lockType == LockType::Discard || lockType == LockType::NoOverwrite)
        contents = Write(m_buffer, lockType);
    if (!contents)
        return false;
    *data = static_cast<char*>(contents) + m_elementSize * firstElement;
    return true;
}

// 180188690
bool CStructuredBufferVulkan::Lock(uint32 firstElement, uint32, void** data, LockType::Enum lockType) {
    *data = nullptr;
    if (lockType == LockType::Normal) {
        m_lockType = lockType;
        m_lockedData.Resize(m_size);
        *data = m_lockedData.Begin() + m_elementSize * firstElement;
        return true;
    }
    if (lockType == LockType::ReadOnly)
        CopyResource();
    return Map(firstElement, data, lockType);
}

// 1801887D0
void CStructuredBufferVulkan::Unlock() {
    if (m_lockType == LockType::Normal) {
        VulkanWriteBuffer(VulkanObject<GfxBufferObject>(m_buffer), 0, m_lockedData.Begin(), m_lockedData.Size());
        m_lockedData.Resize(0);
    }
    m_lockType = static_cast<LockType::Enum>(~0);
}

// ---- constant buffers ----
CConstantBuffer* CConstantBufferVulkan::Construct(CConstantBuffer* buffer, uint32 size) {
    buffer->m_size = size;
    buffer->unk_8 = nullptr;
    buffer->unk_18 = nullptr;
    buffer->m_buffer = EngineObject<ID3D11Buffer>(GfxBufferObject_CreateConstants(size));
    if (!buffer->m_buffer)
        VulkanLogError("a constant buffer");
    return buffer;
}

// 18011F440
void* CConstantBufferVulkan::Lock(IDeviceObject&) {
    return Write(m_buffer, LockType::Discard);
}

// 18011F4A0
void CConstantBufferVulkan::Unlock(IDeviceObject&) {}

// ---- vertex declarations ----
// D3D11TypeConverter 1825ED520, D3D11UsageConverter 1825ED570
FC4_EXTERN const DXGI_FORMAT s_elementFormats[16] __asm__("D3D11TypeConverter");
struct SUsage {
    const char* m_semantic;
    unsigned char m_index;
};
FC4_EXTERN const SUsage s_elementUsages[16] __asm__("D3D11UsageConverter");

// Direct3D hands a shader the bits it finds, whatever it calls them; Vulkan wants the kinds of numbers to agree. 32-bit
// ones can be renamed.
static VkFormat ForShader(VkFormat format, u32 type) {
    static const VkFormat formats[][3] = {
        {VK_FORMAT_R32_UINT, VK_FORMAT_R32_SINT, VK_FORMAT_R32_SFLOAT},
        {VK_FORMAT_R32G32_UINT, VK_FORMAT_R32G32_SINT, VK_FORMAT_R32G32_SFLOAT},
        {VK_FORMAT_R32G32B32_UINT, VK_FORMAT_R32G32B32_SINT, VK_FORMAT_R32G32B32_SFLOAT},
        {VK_FORMAT_R32G32B32A32_UINT, VK_FORMAT_R32G32B32A32_SINT, VK_FORMAT_R32G32B32A32_SFLOAT},
    };
    if (type < 1 || type > 3)
        return format;
    for (const auto& same : formats)
        if (format == same[2])
            return same[type - 1];
    if (GfxVkFormat_IsInteger(format) != (type != 3))
        EnhancedLog("Vulkan: a vertex declaration whose numbers aren't what the shader reads. Format:", format);
    return format;
}

// 18017BAC0
void CVertexDeclarationVulkan::InitializeLayout(const VertexDeclarationElement* const elements, uint32 count,
                                                const CDataBlob* shader) {
    GfxVkVertexLayout layout = {};
    uint32 found = 0;
    m_inputLayout = nullptr;
    for (uint32 i = 0; i < count; ++i) {
        const VertexDeclarationElement& element = elements[i];
        const SUsage& usage = s_elementUsages[element.usage];
        u32 type = 0;
        const int location = Dxbc_InputRegister(shader->m_data, shader->m_size, usage.m_semantic, usage.m_index, &type);
        if (element.stream >= GFXVK_VERTEX_STREAMS)
            return EnhancedLog("Vulkan: a vertex declaration with stream", element.stream);
        if (layout.streamCount <= element.stream)
            layout.streamCount = element.stream + 1;
        if (element.classification) {
            layout.streamRate[element.stream] = VK_VERTEX_INPUT_RATE_INSTANCE;
            if (element.instanceStepRate > 1)
                VULKAN_NOT_YET("vertices that stay for more than one instance");
        }
        if (location < 0)
            continue;  // the shader doesn't want it
        VkVertexInputAttributeDescription& attribute = layout.attributes[layout.attributeCount++];
        attribute.location = location;
        attribute.binding = element.stream;
        attribute.format = ForShader(GfxVkFormat_FromDxgi(s_elementFormats[element.type]), type);
        attribute.offset = element.offset;
        ++found;
    }
    if (found < Dxbc_InputCount(shader->m_data, shader->m_size))
        return EnhancedLog("Vulkan: a vertex declaration lacks what its shader reads. Elements:", count);
    m_inputLayout = EngineObject<ID3D11InputLayout>(GfxVertexLayoutObject_Get(&layout));
    if (!m_inputLayout)
        VulkanLogError("a vertex declaration");
}

// 18017BBD0
void CVertexDeclarationVulkan::SetLayout(IDeviceObject&) {
    g_vulkan->SetVertexLayout(VulkanObject<GfxVertexLayoutObject>(m_inputLayout));
}
