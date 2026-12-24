// Recording into a Vulkan command buffer, with what Direct3D keeps for the game and Vulkan doesn't: what is bound.
// State changes only mark what changed; a draw or dispatch builds what it needs from the marks (a pipeline looked up by
// the state in force, descriptor sets for the stages whose bindings changed, the rendering scope when the targets
// changed).
#pragma once

#include "vulkan/vk_device.h"

// The game has no geometry, hull or domain shaders (docs/shaders.md).
enum GfxVkStage : u32 {
    GFXVK_VS,
    GFXVK_PS,
    GFXVK_GRAPHICS_STAGES,
    GFXVK_CS = GFXVK_GRAPHICS_STAGES,
    GFXVK_STAGES,
};

// Where a shader's registers live in its stage's descriptor set. A graphics stage's set number is its GfxVkStage;
// a compute shader uses set 0. shader_convert.cpp writes its SPIR-V to this.
enum {
    GFXVK_CONSTANT_SLOTS = 16,  // b0-b15 -> bindings 0-15, uniform buffers
    GFXVK_SAMPLER_SLOTS = 16,   // s0-s15 -> bindings 16-31
    GFXVK_RESOURCE_SLOTS = 64,  // t0-t63 -> bindings 32-95: sampled images, read-only storage buffers
    GFXVK_UNORDERED_SLOTS = 8,  // u0-u7  -> bindings 96-103: storage images and buffers
    GFXVK_BINDING_SAMPLER = 16,
    GFXVK_BINDING_RESOURCE = 32,
    GFXVK_BINDING_UNORDERED = 96,
    GFXVK_BINDING_COUNTER = 104,  // the hidden counter of u0-u7 -> bindings 104-111
    GFXVK_BINDINGS = 112,
    // a buffer the shader declares with a texel format is a texel buffer in its t or u binding
    GFXVK_VERTEX_STREAMS = 4,
    GFXVK_VERTEX_ATTRIBUTES = 16,
};

struct GfxVkShaderBinding {
    u32 binding;
    VkDescriptorType type;
};

// Something to be compiled, once: by a worker thread ahead of time, or by the thread that can't go on without it.
struct GfxVkJob {
    enum State : u32 { IDLE, QUEUED, RUNNING, DONE };
    volatile u32 state;
    void (*run)(void* of);
    void* of;
    GfxVkJob* next;
    u32 worker;  // index + 1 of the thread it runs on
};

struct GfxVkShader {
    u64 hash;  // of its code: what pipeline keys hold, and the file of pipelines used before
    GfxVkStage stage;
    bool writes;         // it has read-write resources
    bool runsPerSample;  // a pixel shader that is part of a pipeline with the sample count
    VkShaderModule module;
    VkDescriptorSetLayout setLayout;
    u32 bindingCount;
    GfxVkShaderBinding bindings[GFXVK_BINDINGS];
    VkPipelineLayout layout;  // of a compute shader's pipeline, or of the graphics shader's part of one
    // What is compiled for it alone. Compute: the pipeline. Graphics: its part of a pipeline
    // (VK_EXT_graphics_pipeline_library), of a vertex shader a second one that clamps depth instead of clipping
    VkPipeline compiled[2];
    GfxVkJob jobs[2];
};

struct GfxVkBlendState {
    u64 hash;
    bool alphaToCoverage;
    VkPipelineColorBlendAttachmentState targets[GFXVK_MAX_COLOR_TARGETS];
};

struct GfxVkDepthStencilState {
    u64 hash;
    bool depthTest, depthWrite, stencilTest;
    VkCompareOp depthCompare;
    VkStencilOpState front, back;  // the reference is set per draw
};

struct GfxVkRasterizerState {
    u64 hash;
    VkPolygonMode polygonMode;
    VkCullModeFlags cullMode;
    bool frontCounterClockwise;
    bool depthClip;  // false: depth clamp
    bool scissor;    // the scissor rectangle counts (set per draw: no part of the pipeline)
    float depthBias, depthBiasClamp, slopeScaledDepthBias;
};

struct GfxVkVertexLayout {
    u64 hash;
    u32 attributeCount;
    VkVertexInputAttributeDescription attributes[GFXVK_VERTEX_ATTRIBUTES];
    u32 streamCount;
    VkVertexInputRate streamRate[GFXVK_VERTEX_STREAMS];
};

GfxVkShader* GfxVkShader_Create(GfxVkStage stage, const u32* spirv, u32 wordCount, const GfxVkShaderBinding* bindings,
                                u32 bindingCount);
void GfxVkShader_Destroy(GfxVkShader* shader);  // not while a queued frame uses it
// The state objects are made once from a description (its hash ignored) and live until shutdown, as the game's do.
const GfxVkBlendState* GfxVkBlendState_Create(const GfxVkBlendState* description);
const GfxVkDepthStencilState* GfxVkDepthStencilState_Create(const GfxVkDepthStencilState* description);
const GfxVkRasterizerState* GfxVkRasterizerState_Create(const GfxVkRasterizerState* description);
const GfxVkVertexLayout* GfxVkVertexLayout_Create(const GfxVkVertexLayout* description);

// ---- pipelines ----
// Vulkan compiles shaders together with the state they are used with. What can be set by commands instead is no part of
// the key: depth and stencil, culling, depth bias, viewport, topology within its class.
struct GfxVkPipelineKey {
    u64 shaders[GFXVK_GRAPHICS_STAGES];  // hashes; 0: none
    u64 vertexLayout, blend;
    u32 topologyClass;  // VkPrimitiveTopology of the class
    u32 polygonMode;
    u32 depthClamp;
    u32 colorCount;
    u32 colorFormats[GFXVK_MAX_COLOR_TARGETS];
    u32 depthFormat;
    u32 samples;
};

struct GfxVkPipeline {
    // What the file of used pipelines keeps
    struct Description {
        GfxVkPipelineKey key;
        GfxVkVertexLayout vertexLayout;
        GfxVkBlendState blend;
        u32 unusedFor;  // how many times the game was started since it was drawn with
    } description;
    const GfxVkShader* shaders[GFXVK_GRAPHICS_STAGES];
    VkPipelineLayout layout;       // null until both shaders are there
    VkPipeline volatile pipeline;  // the best so far
    VkPipeline linked, whole;      // from the shaders' parts, quickly; and compiled as one
    GfxVkJob linkJob, wholeJob;
    GfxVkPipeline* waiting[GFXVK_GRAPHICS_STAGES];  // the next one in the list for a shader that isn't loaded
};

// Starts the worker threads and reads the file of the pipelines used before, each of which is compiled as soon as its
// shaders are loaded. Shutdown ends them and writes it; before the shaders go.
void GfxVkPipelines_Start();
void GfxVkPipelines_Shutdown();
// One that can be drawn with now. Where nothing is ready it is made here, and counted: a draw never goes missing for
// it.
const GfxVkPipeline* GfxVkPipeline_Get(const GfxVkPipelineKey* key, const GfxVkShader* const* shaders,
                                       const GfxVkVertexLayout* layout, const GfxVkBlendState* blend);
VkPipeline GfxVkPipeline_GetCompute(const GfxVkShader* shader);
void GfxVkPipelines_DrawLost();  // for the log: something couldn't be drawn
struct GfxVkPipelineStats {
    u32 used, known;          // drawn with; and with those of earlier runs
    u32 ahead;                // compiled by the worker threads
    u32 waits;                // times that the caller had to make something first
    u32 waited, longestWait;  // microseconds
    u32 lost;                 // draws and dispatches
};
GfxVkPipelineStats GfxVkPipelines_Stats();
void GfxVkPipelines_Wait();  // until the worker threads have nothing to do

struct GfxVkStageBindings {
    VkBuffer constantBuffer[GFXVK_CONSTANT_SLOTS];
    VkDeviceSize constantOffset[GFXVK_CONSTANT_SLOTS];
    VkDeviceSize constantRange[GFXVK_CONSTANT_SLOTS];
    VkSampler samplers[GFXVK_SAMPLER_SLOTS];
    GfxVkView resources[GFXVK_RESOURCE_SLOTS];
    GfxVkView unordered[GFXVK_UNORDERED_SLOTS];
    bool dirty;
};

// What a colour or depth-stencil slot draws to: one mip level and some slices of an image, in the view's own format
// (which can be the sRGB one of an image that is read as plain).
struct GfxVkTarget {
    GfxVkImage* image;
    VkImageView view;
    VkFormat format;
    u32 width, height;  // the mip level's
    u32 mip, firstLayer, layerCount;
    bool readOnly;  // depth: shaders may read it at the same time
};

class GfxVkCommands {
public:
    // Recording. One device records one command buffer at a time (the render thread's, or a worker's own).
    void Begin(VkCommandBuffer commands);
    // The next frame's commands, or more of this one's, with everything that was set and bound still so, as a Direct3D
    // context keeps it.
    void Continue(VkCommandBuffer commands, bool sameFrame = false);
    void End();

    // The depth target may be null, and a colour target's image.
    void SetRenderTargets(u32 colorCount, const GfxVkTarget* color, const GfxVkTarget* depth);
    void ClearColor(const GfxVkTarget* target, const float* rgba);
    void ClearDepthStencil(const GfxVkTarget* target, bool clearDepth, float depth, bool clearStencil, u8 stencil);
    void SetViewport(const int* rect, float minDepth, float maxDepth);
    void SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth);
    void SetScissor(const int* rect);
    void SetRenderStates(const GfxVkBlendState* blend, const GfxVkDepthStencilState* depthStencil,
                         const GfxVkRasterizerState* rasterizer, u8 stencilRef);
    void SetBlend(const GfxVkBlendState* blend) { SetRenderStates(blend, depthStencil, rasterizer, stencilRef); }
    void SetDepthStencil(const GfxVkDepthStencilState* state, u8 ref) {
        SetRenderStates(blend, state, rasterizer, ref);
    }
    void SetBlendFactor(const float* rgba);
    void SetShader(GfxVkStage stage, const GfxVkShader* shader);
    void SetVertexLayout(const GfxVkVertexLayout* layout);
    void SetTopology(VkPrimitiveTopology topology);
    void SetVertexBuffer(u32 stream, VkBuffer buffer, VkDeviceSize offset, u32 stride);
    void SetIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType type);

    void SetConstants(GfxVkStage stage, u32 slot, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range);
    void SetSampler(GfxVkStage stage, u32 slot, VkSampler sampler);
    // Everything a slot can hold, at once; null empties it. A buffer's view can carry both a range and texels: the
    // shader's declaration decides which is used.
    void SetResource(GfxVkStage stage, u32 slot, const GfxVkView* view);
    void SetUnordered(GfxVkStage stage, u32 slot, const GfxVkView* view);
    void SetCounter(GfxVkBuffer* counter, u32 value);

    bool Draw(u32 vertexCount, u32 instanceCount, u32 firstVertex, u32 firstInstance);
    bool DrawIndexed(u32 indexCount, u32 instanceCount, u32 firstIndex, int vertexOffset, u32 firstInstance);
    bool Dispatch(u32 x, u32 y, u32 z);
    // What a shader could write, set to a value without one, in order with the shaders around it.
    void ClearUnordered(GfxVkImage* image, const VkImageSubresourceRange* range, const VkClearColorValue* value);
    void ClearUnordered(GfxVkBuffer* buffer, VkDeviceSize offset, VkDeviceSize size, u32 value);
    void CopyLevelToBuffer(GfxVkImage* image, u32 level, u32 slice, GfxVkBuffer* buffer, VkDeviceSize offset);
    // One mip level and slice of a multisampled image to one of a plain one, at a position.
    void ResolveImage(GfxVkImage* to, u32 toLevel, u32 toSlice, u32 x, u32 y, GfxVkImage* from, u32 fromLevel,
                      u32 fromSlice, VkFormat format);
    void CopyParts(GfxVkImage* to, GfxVkImage* from, u32 count, const VkImageCopy* parts);
    void CopyBuffer(GfxVkBuffer* to, GfxVkBuffer* from, const VkBufferCopy* part);
    void CopyLevels(GfxVkImage* to, u32 toLevel, GfxVkImage* from, u32 fromLevel, u32 count);  // of the first slice
    void WriteImage(GfxVkImage* to, VkBuffer from, u32 count,
                    const VkBufferImageCopy* parts);  // parts that don't overlap
    void ReadImage(GfxVkImage* from, VkBuffer to, u32 count, const VkBufferImageCopy* parts);
    // Counts the pixels of draws from here on that pass the depth test. One at a time; ends with the commands at the
    // latest.
    void BeginOcclusion(VkQueryPool query);
    void EndOcclusion();
    // For commands recorded beside the device's own: ends the pass in progress first (the next draw resumes it).
    void EndPass() { EndRendering(); }
    VkCommandBuffer Commands() const { return cmd; }

    u32 drawCount, dispatchCount, pipelineBinds, descriptorSets, renderPasses;
    GfxVkStageBindings bindings[GFXVK_STAGES];

private:
    bool BeginRendering();
    void EndRendering();
    void WaitForWrites();
    bool PrepareIndexed();
    bool PrepareDispatch();
    void WaitForAllWrites();
    void WaitForTransfer();
    void ClearView(const GfxVkTarget* target, VkImageAspectFlags aspects, const VkClearValue* value);
    bool PrepareImages(u32 firstStage, u32 stageCount);
    bool BindDescriptors(u32 firstStage, u32 stageCount, VkPipelineBindPoint bindPoint, VkPipelineLayout layout);
    bool FlushDraw();

    VkCommandBuffer cmd;
    bool rendering;
    VkQueryPool occlusion;  // being counted, or null
    u32 colorCount;
    GfxVkTarget color[GFXVK_MAX_COLOR_TARGETS];
    GfxVkTarget depth;  // no image: none

    const GfxVkShader* shaders[GFXVK_STAGES];
    const GfxVkVertexLayout* vertexLayout;
    const GfxVkBlendState* blend;
    const GfxVkDepthStencilState* depthStencil;
    const GfxVkRasterizerState* rasterizer;
    VkPrimitiveTopology topology;
    const GfxVkPipeline* pipeline;
    VkPipeline boundPipeline;
    VkPipelineLayout boundLayout;

    VkViewport viewport;
    VkRect2D scissor;
    bool viewportEmpty;  // nothing is drawn: Vulkan has no viewport without an area
    u32 stencilRef;
    float blendFactor[4];
    VkBuffer vertexBuffer[GFXVK_VERTEX_STREAMS];
    VkDeviceSize vertexOffset[GFXVK_VERTEX_STREAMS];
    VkDeviceSize vertexStride[GFXVK_VERTEX_STREAMS];
    VkBuffer indexBuffer;
    VkDeviceSize indexOffset;
    VkIndexType indexType;

    bool pipelineDirty, rasterizerDirty, depthStencilDirty, viewportDirty, scissorDirty, stencilDirty, blendFactorDirty,
        topologyDirty, vertexDirty, indexDirty;
    bool imagesDirty;
    bool shaderWrites;  // a dispatch or draw since the last barrier may have written resources
};
