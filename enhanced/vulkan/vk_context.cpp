// What the device draws through (vk_context.h).

#include "vulkan/vk_context.h"
#include "vulkan/vk_format.h"

#include "vulkan/vk_platform.h"

// Binds an object in place of another, holding the new one before letting go of the old.
template <typename T>
static bool Hold(T** slot, T* object) {
    if (*slot == object)
        return false;
    GfxObject_AddRef(object);
    T* old = *slot;
    *slot = object;
    GfxObject_Release(old);
    return true;
}

void VulkanContext::BeginFrame() {
    VkCommandBuffer commands = GfxVk_BeginFrame();
    if (!begun)
        device.Begin(commands);
    else
        device.Continue(commands);
    begun = true;
}

bool VulkanContext::EndFrame(GfxTextureObject* present, GfxVkPresent mode) {
    device.End();
    return GfxVk_EndFrame(present ? &present->image : nullptr, mode);
}

void VulkanContext::Submit() {
    device.End();
    device.Continue(GfxVk_SubmitPart(), true);
}

void VulkanContext::ReleaseAll() {
    SetTargets(0, nullptr, nullptr);
    ReleaseBindings();
}

void VulkanContext::ReleaseBindings() {
    for (u32 stage = 0; stage < GFXVK_STAGES; stage++) {
        for (u32 slot = 0; slot < GFXVK_RESOURCE_SLOTS; slot++)
            SetView((GfxVkStage)stage, slot, nullptr);
        for (u32 slot = 0; slot < GFXVK_UNORDERED_SLOTS; slot++)
            SetReadWriteView((GfxVkStage)stage, slot, nullptr, ~0u);
        for (u32 slot = 0; slot < GFXVK_CONSTANT_SLOTS; slot++)
            SetConstantBuffer((GfxVkStage)stage, slot, nullptr);
        for (u32 slot = 0; slot < GFXVK_SAMPLER_SLOTS; slot++)
            SetSampler((GfxVkStage)stage, slot, nullptr);
    }
    for (u32 stream = 0; stream < GFXVK_VERTEX_STREAMS; stream++)
        SetVertexBuffer(stream, nullptr, 0, 0);
    SetIndexBuffer(nullptr);
    SetVertexLayout(nullptr);
}

void VulkanContext::SetTargets(u32 count, GfxTargetObject* const* colors, GfxTargetObject* depth) {
    GfxVkTarget newTargets[GFXVK_MAX_COLOR_TARGETS] = {};
    for (u32 i = 0; i < GFXVK_MAX_COLOR_TARGETS; i++) {
        GfxTargetObject* color = i < count ? colors[i] : nullptr;
        if (color)
            newTargets[i] = color->target;
        Hold(&targets[i], color);
    }
    Hold(&depthTarget, depth);
    device.SetRenderTargets(count, newTargets, depth ? &depth->target : nullptr);
}

void VulkanContext::SetTargetsOnly(u32 count, GfxTargetObject* const* colors, GfxTargetObject* depth) {
    SetTargets(count, colors, depth);
    for (u32 slot = 0; slot < GFXVK_UNORDERED_SLOTS; slot++)
        SetReadWriteView(GFXVK_PS, slot, nullptr, ~0u);
}

void VulkanContext::SetView(GfxVkStage stage, u32 slot, GfxViewObject* view) {
    if (!Hold(&views[stage][slot], view))
        return;
    const u64 bit = 1ull << slot;
    if (view && view->resource->kind == GFXOBJ_BUFFER)
        bufferViews[stage] |= bit;
    else
        bufferViews[stage] &= ~bit;
    device.SetResource(stage, slot, view ? GfxViewObject_Use(view) : nullptr);
}

void VulkanContext::SetReadWriteView(GfxVkStage stage, u32 slot, GfxViewObject* view, u32 initialCount) {
    if (view && view->view.counter && initialCount != ~0u)
        device.SetCounter(&view->counter, initialCount);
    if (!Hold(&readWriteViews[stage][slot], view))
        return;
    const u8 bit = (u8)(1u << slot);
    if (view && view->resource->kind == GFXOBJ_BUFFER)
        readWriteBufferViews[stage] |= bit;
    else
        readWriteBufferViews[stage] &= (u8)~bit;
    device.SetUnordered(stage, slot, view ? GfxViewObject_Use(view) : nullptr);
}

void VulkanContext::SetSampler(GfxVkStage stage, u32 slot, GfxSamplerObject* sampler) {
    device.SetSampler(stage, slot, sampler ? sampler->sampler : VK_NULL_HANDLE);
}

void VulkanContext::SetConstantBuffer(GfxVkStage stage, u32 slot, GfxBufferObject* buffer) {
    if (!Hold(&constants[stage][slot], buffer))
        return;
    const u16 bit = (u16)(1u << slot);
    if (buffer) {
        constantSlots[stage] |= bit;
    } else {
        constantSlots[stage] &= (u16)~bit;
        device.SetConstants(stage, slot, VK_NULL_HANDLE, 0, 0);
    }
}

void VulkanContext::SetShader(GfxVkStage stage, GfxShaderObject* shader) {
    device.SetShader(stage, shader ? shader->shader : nullptr);
}

void VulkanContext::SetVertexLayout(GfxVertexLayoutObject* layout) {
    device.SetVertexLayout(layout ? layout->state : nullptr);
}

void VulkanContext::SetStates(GfxBlendObject* blend, GfxDepthStencilObject* depthStencil,
                              GfxRasterizerObject* rasterizer, u8 stencilRef) {
    device.SetRenderStates(blend ? blend->state : nullptr, depthStencil ? depthStencil->state : nullptr,
                           rasterizer ? rasterizer->state : nullptr, stencilRef);
}

void VulkanContext::SetBlend(GfxBlendObject* blend) {
    device.SetBlend(blend ? blend->state : nullptr);
}

void VulkanContext::SetDepthStencil(GfxDepthStencilObject* depthStencil, u8 stencilRef) {
    device.SetDepthStencil(depthStencil ? depthStencil->state : nullptr, stencilRef);
}

void VulkanContext::SetVertexBuffer(u32 stream, GfxBufferObject* buffer, u32 offset, u32 stride) {
    Hold(&streams[stream], buffer);
    streamOffsets[stream] = offset;
    streamStrides[stream] = stride;
}

void VulkanContext::SetIndexBuffer(GfxBufferObject* buffer) {
    Hold(&indexBuffer, buffer);
}

// Settles which copy of each buffer the stages read, and notes that this frame reads it.
void VulkanContext::PrepareBuffers(u32 firstStage, u32 stageCount) {
    for (u32 stage = firstStage; stage < firstStage + stageCount; stage++) {
        for (u64 slots = bufferViews[stage]; slots; slots &= slots - 1) {
            const u32 slot = (u32)__builtin_ctzll(slots);
            const GfxVkView* view = GfxViewObject_Use(views[stage][slot]);
            if (device.bindings[stage].resources[slot].buffer != view->buffer)
                device.SetResource((GfxVkStage)stage, slot, view);
        }
        for (u32 slots = readWriteBufferViews[stage]; slots; slots &= slots - 1)
            GfxViewObject_Use(readWriteViews[stage][__builtin_ctz(slots)]);
        const u32 most = gfxVk.properties.limits.maxUniformBufferRange;
        for (u32 slots = constantSlots[stage]; slots; slots &= slots - 1) {
            const u32 slot = (u32)__builtin_ctz(slots);
            GfxBufferObject* buffer = constants[stage][slot];
            const u32 size = buffer->size < most ? buffer->size : most;
            if (!buffer->constants)
                device.SetConstants((GfxVkStage)stage, slot, GfxBufferObject_Use(buffer)->buffer, 0, size);
            else if (const GfxVkUpload* at = GfxBufferObject_Constants(buffer))
                device.SetConstants((GfxVkStage)stage, slot, at->buffer, at->offset, size);
        }
    }
}

void VulkanContext::PrepareDraw() {
    PrepareBuffers(0, GFXVK_GRAPHICS_STAGES);
    for (u32 stream = 0; stream < GFXVK_VERTEX_STREAMS; stream++)
        device.SetVertexBuffer(stream, streams[stream] ? GfxBufferObject_Use(streams[stream])->buffer : VK_NULL_HANDLE,
                               streamOffsets[stream], streamStrides[stream]);
    device.SetIndexBuffer(indexBuffer ? GfxBufferObject_Use(indexBuffer)->buffer : VK_NULL_HANDLE, 0,
                          VK_INDEX_TYPE_UINT16);
}

bool VulkanContext::Draw(u32 vertexCount, u32 instanceCount, u32 firstVertex, u32 firstInstance) {
    PrepareDraw();
    return device.Draw(vertexCount, instanceCount, firstVertex, firstInstance);
}

bool VulkanContext::DrawIndexed(u32 indexCount, u32 instanceCount, u32 firstIndex, int baseVertex, u32 firstInstance) {
    PrepareDraw();
    return device.DrawIndexed(indexCount, instanceCount, firstIndex, baseVertex, firstInstance);
}

bool VulkanContext::Dispatch(u32 x, u32 y, u32 z) {
    PrepareBuffers(GFXVK_CS, 1);
    return device.Dispatch(x, y, z);
}

bool VulkanContext::ClearReadWriteView(GfxViewObject* view, const u32* values) {
    if (!view)
        return false;
    const bool zero = !(values[0] | values[1] | values[2] | values[3]);
    const GfxVkView* of = GfxViewObject_Use(view);
    if (of->buffer) {
        const bool words = view->texels == VK_FORMAT_UNDEFINED || view->texels == VK_FORMAT_R32_UINT ||
                           view->texels == VK_FORMAT_R32_SINT;
        if (!zero && !words) {
            GfxVk_SetError("clearing a buffer of small or several values to other than 0", 0);
            return false;
        }
        device.ClearUnordered(of->buffer, of->offset, of->range, values[0]);
        return true;
    }
    if (!zero && (!GfxVkFormat_IsInteger(view->format) || view->format != of->image->format)) {
        GfxVk_SetError("clearing an image that isn't of integers to integers other than 0", 0);
        return false;
    }
    VkClearColorValue value;
    memcpy(value.uint32, values, sizeof(value.uint32));
    device.ClearUnordered(of->image, &view->range, &value);
    return true;
}
