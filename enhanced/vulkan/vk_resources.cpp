// Buffers, images, views and samplers (vk_device.h).

#include "vulkan/vk_platform.h"
#include "vulkan/vk_device.h"
#include "vulkan/vk_format.h"

bool GfxVkBuffer_Create(GfxVkBuffer* buffer, VkDeviceSize size, VkBufferUsageFlags usage, bool hostVisible) {
    memset(buffer, 0, sizeof(*buffer));
    VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkResult result = vk.CreateBuffer(gfxVk.device, &info, nullptr, &buffer->buffer);
    if (result != VK_SUCCESS) {
        GfxVk_SetError("vkCreateBuffer", result);
        return false;
    }
    VkMemoryRequirements requirements;
    vk.GetBufferMemoryRequirements(gfxVk.device, buffer->buffer, &requirements);
    const VkMemoryPropertyFlags properties =
        hostVisible ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
                    : (VkMemoryPropertyFlags)VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    if (!GfxVkMemory_Alloc(&requirements, properties, &buffer->allocation)) {
        vk.DestroyBuffer(gfxVk.device, buffer->buffer, nullptr);
        buffer->buffer = VK_NULL_HANDLE;
        return false;
    }
    result = vk.BindBufferMemory(gfxVk.device, buffer->buffer, buffer->allocation.memory, buffer->allocation.offset);
    if (result != VK_SUCCESS) {
        GfxVk_SetError("vkBindBufferMemory", result);
        return false;
    }
    buffer->size = size;
    buffer->usage = usage;
    return true;
}

VkBufferView GfxVkBuffer_CreateView(GfxVkBuffer* buffer, VkFormat format, VkDeviceSize offset, VkDeviceSize range) {
    VkBufferViewCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO};
    info.buffer = buffer->buffer;
    info.format = format;
    info.offset = offset;
    info.range = range ? range : VK_WHOLE_SIZE;
    VkBufferView view = VK_NULL_HANDLE;
    const VkResult result = vk.CreateBufferView(gfxVk.device, &info, nullptr, &view);
    if (result != VK_SUCCESS)
        GfxVk_SetError("vkCreateBufferView", result);
    return view;
}

static VkImageAspectFlags AspectOf(VkFormat format) {
    switch (format) {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_D32_SFLOAT:
    case VK_FORMAT_X8_D24_UNORM_PACK32:
        return VK_IMAGE_ASPECT_DEPTH_BIT;
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT:
    case VK_FORMAT_D16_UNORM_S8_UINT:
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    default:
        return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

VkImageView GfxVkImage_CreateView(GfxVkImage* image, VkImageViewType type, u32 firstMip, u32 mipCount, u32 firstLayer,
                                  u32 layerCount) {
    VkImageViewCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image->image;
    info.viewType = type;
    info.format = image->format;
    // a view shaders sample reads depth only; attachments use both aspects through the image's own view
    info.subresourceRange.aspectMask = image->aspect;
    info.subresourceRange.baseMipLevel = firstMip;
    info.subresourceRange.levelCount = mipCount;
    info.subresourceRange.baseArrayLayer = firstLayer;
    info.subresourceRange.layerCount = layerCount;
    VkImageView view = VK_NULL_HANDLE;
    VkResult result = vk.CreateImageView(gfxVk.device, &info, nullptr, &view);
    if (result != VK_SUCCESS)
        GfxVk_SetError("vkCreateImageView", result);
    return view;
}

bool GfxVkImage_Create(GfxVkImage* image, const GfxVkImageParms* parms) {
    memset(image, 0, sizeof(*image));
    const bool volume = parms->volume || parms->depth > 1;
    VkImageCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = volume ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    info.format = parms->format;
    info.extent.width = parms->width;
    info.extent.height = parms->height;
    info.extent.depth = parms->depth;
    info.mipLevels = parms->mipLevels;
    info.arrayLayers = parms->arrayLayers;
    info.samples = parms->samples;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = parms->usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (parms->cube)
        info.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    VkImageFormatListCreateInfo formats = {VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO};
    if (parms->mutableFormat) {
        info.flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
        formats.viewFormatCount = parms->viewFormatCount;
        formats.pViewFormats = parms->viewFormats;
        if (parms->viewFormatCount)
            info.pNext = &formats;
    }
    VkResult result = vk.CreateImage(gfxVk.device, &info, nullptr, &image->image);
    if (result != VK_SUCCESS) {
        GfxVk_SetError("vkCreateImage", result);
        return false;
    }
    VkMemoryRequirements requirements;
    vk.GetImageMemoryRequirements(gfxVk.device, image->image, &requirements);
    if (!GfxVkMemory_Alloc(&requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &image->allocation)) {
        vk.DestroyImage(gfxVk.device, image->image, nullptr);
        image->image = VK_NULL_HANDLE;
        return false;
    }
    result = vk.BindImageMemory(gfxVk.device, image->image, image->allocation.memory, image->allocation.offset);
    if (result != VK_SUCCESS) {
        GfxVk_SetError("vkBindImageMemory", result);
        return false;
    }
    image->format = parms->format;
    image->extent = info.extent;
    image->mipLevels = parms->mipLevels;
    image->arrayLayers = parms->arrayLayers;
    image->samples = parms->samples;
    image->aspect = AspectOf(parms->format);
    image->usage = parms->usage;
    image->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    image->ownsImage = true;
    const VkImageViewType type =
        volume                   ? VK_IMAGE_VIEW_TYPE_3D
        : parms->cube            ? (parms->arrayLayers > 6 ? VK_IMAGE_VIEW_TYPE_CUBE_ARRAY : VK_IMAGE_VIEW_TYPE_CUBE)
        : parms->arrayLayers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY
                                 : VK_IMAGE_VIEW_TYPE_2D;
    image->view = GfxVkImage_CreateView(image, type, 0, parms->mipLevels, 0, parms->arrayLayers);
    return image->view != VK_NULL_HANDLE;
}

// What the GPU may be doing with an image in a layout: the pipeline stages and the kinds of access. A transition
// waits for the old layout's and makes the image available to the new one's, and nothing wider than that.
struct LayoutUse {
    VkPipelineStageFlags2 stages;
    VkAccessFlags2 access;
};

static LayoutUse UseOf(VkImageLayout layout) {
    const VkPipelineStageFlags2 shaders = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                                          VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkPipelineStageFlags2 depth =
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    switch (layout) {
    case VK_IMAGE_LAYOUT_UNDEFINED:
        // Contents not kept, but the image may still be in use: a swapchain image is the display's until the
        // frame's semaphore, which this has to follow.
        return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_NONE};
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT};
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
        return {depth, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
        return {depth | shaders, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT};
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
        return {shaders, VK_ACCESS_2_SHADER_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT | VK_PIPELINE_STAGE_2_RESOLVE_BIT,
                VK_ACCESS_2_TRANSFER_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT | VK_PIPELINE_STAGE_2_RESOLVE_BIT |
                    VK_PIPELINE_STAGE_2_CLEAR_BIT,
                VK_ACCESS_2_TRANSFER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
        // the semaphore that the display waits for has to follow the change of layout
        return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_NONE};
    default:  // GENERAL: read and written by shaders (storage images), cleared and copied
        return {shaders | VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_CLEAR_BIT,
                VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_READ_BIT |
                    VK_ACCESS_2_TRANSFER_WRITE_BIT};
    }
}

VkImageSubresourceRange GfxVkView_Range(const GfxVkView* view) {
    if (view->imageRange.levelCount)
        return view->imageRange;
    return {view->image->aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
}

// A range with its counts worked out. False when it is the whole image.
static bool PartOf(const GfxVkImage* image, const VkImageSubresourceRange* range, VkImageSubresourceRange* part) {
    *part = {image->aspect, 0, image->mipLevels, 0, image->arrayLayers};
    if (!range)
        return false;
    part->baseMipLevel = range->baseMipLevel;
    part->baseArrayLayer = range->baseArrayLayer;
    part->levelCount =
        range->levelCount == VK_REMAINING_MIP_LEVELS ? image->mipLevels - range->baseMipLevel : range->levelCount;
    part->layerCount =
        range->layerCount == VK_REMAINING_ARRAY_LAYERS ? image->arrayLayers - range->baseArrayLayer : range->layerCount;
    return part->levelCount < image->mipLevels || part->layerCount < image->arrayLayers;
}

// VkImageLayouts as bytes: only these are used.
static const VkImageLayout s_layouts[] = {
    VK_IMAGE_LAYOUT_UNDEFINED,
    VK_IMAGE_LAYOUT_GENERAL,
    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
};

static u8 LayoutIndex(VkImageLayout layout) {
    u8 i = 0;
    while (s_layouts[i] != layout)
        i++;
    return i;
}

static VkImageLayout PartLayout(const GfxVkImage* image, u32 mip, u32 layer) {
    return image->partLayouts ? s_layouts[image->partLayouts[layer * image->mipLevels + mip]] : image->layout;
}

bool GfxVkImage_IsIn(const GfxVkImage* image, const VkImageSubresourceRange* range, VkImageLayout layout) {
    if (!image->partLayouts)
        return image->layout == layout;
    VkImageSubresourceRange part;
    PartOf(image, range, &part);
    for (u32 layer = part.baseArrayLayer; layer < part.baseArrayLayer + part.layerCount; layer++)
        for (u32 mip = part.baseMipLevel; mip < part.baseMipLevel + part.levelCount; mip++)
            if (PartLayout(image, mip, layer) != layout)
                return false;
    return true;
}

static void Barrier(VkCommandBuffer cmd, const GfxVkImage* image, VkImageLayout before, VkImageLayout after,
                    const VkImageSubresourceRange* range) {
    // one that was copied to can be copied to again only after that
    if (before == after && after != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        return;
    const LayoutUse from = UseOf(before), to = UseOf(after);
    VkImageMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    barrier.srcStageMask = from.stages;
    barrier.srcAccessMask = from.access;
    barrier.dstStageMask = to.stages;
    barrier.dstAccessMask = to.access;
    barrier.oldLayout = before;
    barrier.newLayout = after;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image->image;
    barrier.subresourceRange = *range;
    VkDependencyInfo dependency = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(cmd, &dependency);
}

void GfxVkImage_Transition(VkCommandBuffer cmd, GfxVkImage* image, VkImageLayout layout,
                           const VkImageSubresourceRange* range) {
    VkImageSubresourceRange part;
    const bool isPart = PartOf(image, range, &part);
    if (!image->partLayouts) {
        if (isPart && image->layout != layout) {
            // from here on its parts differ
            const u32 count = image->mipLevels * image->arrayLayers;
            u8* parts = (u8*)GfxVkPlatform_Alloc(count);
            if (!parts) {
                GfxVk_SetError("out of memory for an image's layouts", 0);
                return;
            }
            memset(parts, LayoutIndex(image->layout), count);
            image->partLayouts = parts;
        } else {
            Barrier(cmd, image, image->layout, layout, &part);
            image->layout = layout;
            return;
        }
    }
    for (u32 layer = part.baseArrayLayer; layer < part.baseArrayLayer + part.layerCount; layer++) {
        for (u32 mip = part.baseMipLevel; mip < part.baseMipLevel + part.levelCount;) {
            const VkImageLayout before = PartLayout(image, mip, layer);
            VkImageSubresourceRange run = {part.aspectMask, mip, 0, layer, 1};
            for (; mip < part.baseMipLevel + part.levelCount && PartLayout(image, mip, layer) == before; mip++)
                run.levelCount++;
            Barrier(cmd, image, before, layout, &run);
            memset(image->partLayouts + layer * image->mipLevels + run.baseMipLevel, LayoutIndex(layout),
                   run.levelCount);
        }
    }
    if (!isPart) {
        GfxVkPlatform_Free(image->partLayouts);
        image->partLayouts = nullptr;
        image->layout = layout;
    }
}

VkImageLayout GfxVkImage_ReadLayout(const GfxVkImage* image) {
    return image->usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
                                                                      : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

void GfxVkImage_RecordLevels(VkCommandBuffer cmd, GfxVkImage* to, u32 toLevel, GfxVkImage* from, u32 fromLevel,
                             u32 count, u32 sliceCount, u32 toSlice) {
    for (u32 i = 0; i < count; i++) {
        const VkExtent3D source = GfxVkImage_LevelExtent(from, fromLevel + i),
                         dest = GfxVkImage_LevelExtent(to, toLevel + i);
        VkImageCopy copy = {};
        copy.srcSubresource = {from->aspect, fromLevel + i, 0, sliceCount};
        copy.dstSubresource = {to->aspect, toLevel + i, toSlice, sliceCount};
        copy.extent = {source.width < dest.width ? source.width : dest.width,
                       source.height < dest.height ? source.height : dest.height,
                       source.depth < dest.depth ? source.depth : dest.depth};
        vk.CmdCopyImage(cmd, from->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->image,
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    }
}

VkSampler GfxVkSampler_Create(const VkSamplerCreateInfo* info) {
    VkSampler sampler = VK_NULL_HANDLE;
    VkResult result = vk.CreateSampler(gfxVk.device, info, nullptr, &sampler);
    if (result != VK_SUCCESS)
        GfxVk_SetError("vkCreateSampler", result);
    return sampler;
}
