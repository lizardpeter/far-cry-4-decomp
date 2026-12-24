// What the device draws through, in place of an ID3D11DeviceContext and the engine's cache of it (SStateCache).
//
// It binds the engine's objects (vk_objects.h) to a GfxVkCommands. The engine binds an object once and may then change
// what is in it: a dynamic buffer moves to a new copy when its contents are dropped. So the context remembers the
// objects, holds them while they are bound, and settles what each one is at the draw.
#pragma once

#include "vulkan/vk_objects.h"

struct VulkanContext : GfxObject {
    enum { Kind = GFXOBJ_CONTEXT };

    // A frame, for the context that has the frame's command buffer: everything bound stays bound.
    void BeginFrame();
    bool EndFrame(GfxTextureObject* present = nullptr, GfxVkPresent mode = GFXVK_PRESENT_IMMEDIATE);
    void Submit();           // sends what the frame has recorded so far to the GPU
    void ReleaseAll();       // unbinds everything
    void ReleaseBindings();  // everything but the targets, the shaders and the states

    void SetTargets(u32 count, GfxTargetObject* const* colors, GfxTargetObject* depth);
    // As OMSetRenderTargets: the pixel shader's read-write views are unbound with the old targets.
    void SetTargetsOnly(u32 count, GfxTargetObject* const* colors, GfxTargetObject* depth);
    void SetView(GfxVkStage stage, u32 slot, GfxViewObject* view);
    void SetReadWriteView(GfxVkStage stage, u32 slot, GfxViewObject* view, u32 initialCount);  // ~0: the counter stays
    void SetSampler(GfxVkStage stage, u32 slot, GfxSamplerObject* sampler);
    void SetConstantBuffer(GfxVkStage stage, u32 slot, GfxBufferObject* buffer);
    void SetShader(GfxVkStage stage, GfxShaderObject* shader);
    void SetVertexLayout(GfxVertexLayoutObject* layout);
    void SetStates(GfxBlendObject* blend, GfxDepthStencilObject* depthStencil, GfxRasterizerObject* rasterizer,
                   u8 stencilRef);
    void SetBlend(GfxBlendObject* blend);  // these two leave the other states
    void SetDepthStencil(GfxDepthStencilObject* depthStencil, u8 stencilRef);
    void SetVertexBuffer(u32 stream, GfxBufferObject* buffer, u32 offset, u32 stride);
    void SetIndexBuffer(GfxBufferObject* buffer);  // 16-bit indices

    bool Draw(u32 vertexCount, u32 instanceCount, u32 firstVertex, u32 firstInstance);
    bool DrawIndexed(u32 indexCount, u32 instanceCount, u32 firstIndex, int baseVertex, u32 firstInstance);
    bool Dispatch(u32 x, u32 y, u32 z);
    // As ClearUnorderedAccessViewUint: the values as they are, for a view of integers. For others only nothing can be
    // cleared to (0 is 0 in every format), and with a buffer's view of no format the first value goes everywhere.
    bool ClearReadWriteView(GfxViewObject* view, const u32* values);

    GfxVkCommands device;
    GfxTargetObject *targets[GFXVK_MAX_COLOR_TARGETS], *depthTarget;
    GfxViewObject* views[GFXVK_STAGES][GFXVK_RESOURCE_SLOTS];
    GfxViewObject* readWriteViews[GFXVK_STAGES][GFXVK_UNORDERED_SLOTS];
    GfxBufferObject* constants[GFXVK_STAGES][GFXVK_CONSTANT_SLOTS];
    GfxBufferObject* streams[GFXVK_VERTEX_STREAMS];
    u32 streamOffsets[GFXVK_VERTEX_STREAMS], streamStrides[GFXVK_VERTEX_STREAMS];
    GfxBufferObject* indexBuffer;
    u16 constantSlots[GFXVK_STAGES];  // a bit per slot of `constants` that isn't empty
    u64 bufferViews[GFXVK_STAGES];    // and of `views` that is a buffer's
    u8 readWriteBufferViews[GFXVK_STAGES];

private:
    void PrepareBuffers(u32 firstStage, u32 stageCount);
    void PrepareDraw();
    bool begun;
};

VulkanContext* VulkanContext_Create();
