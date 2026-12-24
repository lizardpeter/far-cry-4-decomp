// What the engine's device pointers point at when it draws with Vulkan.
//
// The engine keeps a pointer for each buffer, view, state object and shader it makes, in its own structures (CTexture's
// m_nativeResource, CVertexBuffer's m_vertexBuffer, ...). With Direct3D they are COM objects; here they are these, in
// the same fields, so that no engine structure changes shape. Only the device layer looks inside, with one exception:
// code that holds a com_ptr counts references through the first three methods every COM object has. So an object starts
// with a method table whose AddRef and Release work, and every other entry stops the game naming the method: a function
// that still speaks Direct3D has been reached.
//
// Everything is counted: a view holds its resource, and what is bound is held by the context (vk_context.h), so
// releasing something while it is bound is as safe as it is in Direct3D. What Vulkan objects are inside go through the
// device's retire lists.
#pragma once

#include "vulkan/vk_commands.h"

enum GfxObjectKind : u32 {
    GFXOBJ_CONTEXT,
    GFXOBJ_BUFFER,
    GFXOBJ_TEXTURE,
    GFXOBJ_VIEW,    // read by shaders, or read and written
    GFXOBJ_TARGET,  // drawn to: colour or depth-stencil
    GFXOBJ_SAMPLER,
    GFXOBJ_SHADER,
    GFXOBJ_VERTEX_LAYOUT,
    GFXOBJ_BLEND,
    GFXOBJ_DEPTH_STENCIL,
    GFXOBJ_RASTERIZER,
    GFXOBJ_QUERY,
    GFXOBJ_READ_BACK,
};

struct GfxObject {
    const void* const* methods;
    volatile int references;
    GfxObjectKind kind;
    GfxObject *next, *previous;  // every object there is
};

void GfxObject_AddRef(GfxObject* object);  // null is allowed
int GfxObject_Release(GfxObject* object);  // the references left

// The object behind an engine pointer, or null with an error noted when it is something else.
GfxObject* GfxObject_Check(void* pointer, GfxObjectKind kind);
template <typename T>
inline T* GfxObject_As(void* pointer) {
    return (T*)GfxObject_Check(pointer, (GfxObjectKind)T::Kind);
}

// A buffer. One the CPU rewrites (dynamic) has several copies: discarding its contents moves on to one the GPU is done
// with, which is what Direct3D's driver does behind Map. Constants are rewritten for almost every draw, so those are
// kept here and copied to the frame's upload memory when a draw needs them.
struct GfxBufferCopy {
    GfxVkBuffer buffer;
    u64 usedFrame;  // the last frame a command that reads it was recorded in, 0 for none
};

struct GfxBufferObject : GfxObject {
    enum { Kind = GFXOBJ_BUFFER };
    u32 size;
    bool dynamic;
    u8* constants;                // the contents of a constant buffer, null for the others
    GfxVkUpload constantsAt;      // where they are in the frame's upload memory
    volatile u64 constantsFrame;  // the frame that is so for; 0 when they have been written since
    u32 current, copyCount;
    GfxBufferCopy** copies;  // each stays where it is: views point into them
    volatile u32 moves;      // goes up when `current` changes
};

GfxBufferObject* GfxBufferObject_Create(u32 size, bool dynamic, const void* data);
GfxBufferObject* GfxBufferObject_CreateConstants(u32 size);
// Where to write a dynamic buffer: its contents kept, or dropped.
void* GfxBufferObject_Map(GfxBufferObject* buffer, bool discard);
// Where the constants are for the commands recorded now; null when memory ran out.
const GfxVkUpload* GfxBufferObject_Constants(GfxBufferObject* buffer);
// The copy commands recorded now should use; notes that this frame uses it.
GfxVkBuffer* GfxBufferObject_Use(GfxBufferObject* buffer);

struct GfxTextureObject : GfxObject {
    enum { Kind = GFXOBJ_TEXTURE };
    GfxVkImage image;    // a staging texture's only describes it
    u8* bits;            // every level of every slice for the CPU: a staging texture's, or a dynamic one's copy
    GfxVkBuffer memory;  // a staging texture's bits, for the GPU's copies
    volatile u64 point;  // GfxVk_Point when it was last copied to or from, 0 before
};
GfxTextureObject* GfxTextureObject_Create(const GfxVkImageParms* parms, const GfxVkPixels* pixels);
GfxTextureObject* GfxTextureObject_CreateStaging(const GfxVkImageParms* parms);
bool GfxTextureObject_KeepBits(GfxTextureObject* texture);  // makes it dynamic
// Where a level of a slice is in the bits: rows of texels, or of a compressed format's blocks, without gaps.
struct GfxTexturePlace {
    u64 offset, size;
    u32 rowPitch, slicePitch;
};
GfxTexturePlace GfxTextureObject_Place(const GfxTextureObject* texture, u32 level, u32 slice);

// What a shader reads or writes a resource through.
struct GfxViewObject : GfxObject {
    enum { Kind = GFXOBJ_VIEW };
    GfxObject* resource;            // held
    GfxVkView view;                 // for a buffer, of its current copy when last looked
    VkFormat texels;                // a buffer view's texel format, or VK_FORMAT_UNDEFINED
    u32 moves;                      // the buffer's when `view` was made
    GfxVkBuffer counter;            // hidden counter of a read-write view, when it has one
    VkImageSubresourceRange range;  // an image view's part of the image, and its format
    VkFormat format;
};
GfxViewObject* GfxViewObject_CreateImage(GfxTextureObject* texture, VkFormat format, VkImageViewType type,
                                         VkImageAspectFlags aspect, u32 firstMip, u32 mipCount, u32 firstLayer,
                                         u32 layerCount, VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT,
                                         VkComponentMapping components = {});
GfxViewObject* GfxViewObject_CreateBuffer(GfxBufferObject* buffer, VkFormat texels, VkDeviceSize offset,
                                          VkDeviceSize range, bool counter);
// The view as bound now; a dynamic buffer's moves with its buffer.
const GfxVkView* GfxViewObject_Use(GfxViewObject* view);

struct GfxTargetObject : GfxObject {
    enum { Kind = GFXOBJ_TARGET };
    GfxTextureObject* texture;  // held
    GfxVkTarget target;
};
GfxTargetObject* GfxTargetObject_Create(GfxTextureObject* texture, VkFormat format, u32 mip, u32 firstLayer,
                                        u32 layerCount, bool readOnly = false);

struct GfxSamplerObject : GfxObject {
    enum { Kind = GFXOBJ_SAMPLER };
    VkSampler sampler;
};
GfxSamplerObject* GfxSamplerObject_Create(const VkSamplerCreateInfo* info);

struct GfxShaderObject : GfxObject {
    enum { Kind = GFXOBJ_SHADER };
    GfxVkShader* shader;
};
// The same bytecode gives the same shader, however often it is loaded: the engine loads its shaders again with every
// map, and pipelines are found by the shaders' identities. Kept until shutdown.
GfxShaderObject* GfxShaderObject_Get(GfxVkStage stage, const void* bytecode, u32 length);

struct GfxVertexLayoutObject : GfxObject {
    enum { Kind = GFXOBJ_VERTEX_LAYOUT };
    const GfxVkVertexLayout* state;
};

// One per description, however often it is asked for, kept until shutdown.
GfxVertexLayoutObject* GfxVertexLayoutObject_Get(const GfxVkVertexLayout* description);
struct GfxBlendObject : GfxObject {
    enum { Kind = GFXOBJ_BLEND };
    const GfxVkBlendState* state;
};
struct GfxDepthStencilObject : GfxObject {
    enum { Kind = GFXOBJ_DEPTH_STENCIL };
    const GfxVkDepthStencilState* state;
};
struct GfxRasterizerObject : GfxObject {
    enum { Kind = GFXOBJ_RASTERIZER };
    const GfxVkRasterizerState* state;
};

// A point in the GPU's work, for the CPU to ask whether it has been passed (Direct3D's event queries); and, for an
// occlusion query, how many pixels drawn between its beginning and there passed the depth test.
struct GfxQueryObject : GfxObject {
    enum { Kind = GFXOBJ_QUERY };
    VkQueryPool pool;    // of one; null for an event
    volatile u64 point;  // GfxVk_Point when it was last ended, 0 before
};
GfxQueryObject* GfxQueryObject_Create(bool occlusion = false);

// Memory the GPU copies to for the CPU to read (Direct3D's staging resources).
struct GfxReadBackObject : GfxObject {
    enum { Kind = GFXOBJ_READ_BACK };
    GfxVkBuffer buffer;  // zero until it is copied to
    volatile u64 point;  // GfxVk_Point when it was last copied to, 0 before
};
GfxReadBackObject* GfxReadBackObject_Create(VkDeviceSize size);

GfxBlendObject* GfxBlendObject_Get(const GfxVkBlendState* description);
GfxDepthStencilObject* GfxDepthStencilObject_Get(const GfxVkDepthStencilState* description);
GfxRasterizerObject* GfxRasterizerObject_Get(const GfxVkRasterizerState* description);
// After the GPU is idle: the shared ones (shaders, layouts, states), and whatever the engine never releases.
void GfxObjects_Shutdown();
