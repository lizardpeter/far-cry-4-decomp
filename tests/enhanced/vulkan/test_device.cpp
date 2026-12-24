// Draws with the renderer's own Vulkan layer (enhanced/vulkan) and the game's shaders, and compares pixels. run.py
// builds it, gives it the shaders, and fails on any message of the validation layer.
//
//   test_device <folder with the shaders run.py names> <test> ...
#include "vulkan/vk_context.h"
#include "vulkan/vk_format.h"
#include "vulkan/vk_platform.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

static int s_failures;
static std::string s_folder;

#define CHECK(condition, ...)                           \
    do {                                                \
        if (!(condition)) {                             \
            s_failures++;                               \
            printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                        \
            printf(" [%s]\n", gfxVk.error);             \
        }                                               \
    } while (0)

static GfxShaderObject* Shader(const char* name, GfxVkStage stage) {
    FILE* in = fopen((s_folder + "/" + name).c_str(), "rb");
    if (!in) {
        printf("no shader %s\n", name);
        exit(2);
    }
    std::vector<char> code(1 << 20);
    code.resize(fread(code.data(), 1, code.size(), in));
    fclose(in);
    GfxShaderObject* shader = GfxShaderObject_Get(stage, code.data(), (u32)code.size());
    CHECK(shader, "%s", name);
    return shader;
}

static GfxTextureObject* Texture(VkFormat format, u32 width, u32 height, u32 mips, u32 samples, VkImageUsageFlags usage,
                                 const void* pixels) {
    GfxVkImageParms parms = {};
    parms.format = format;
    parms.width = width;
    parms.height = height;
    parms.depth = parms.arrayLayers = 1;
    parms.mipLevels = mips;
    parms.samples = (VkSampleCountFlagBits)samples;
    parms.usage = usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    const GfxVkPixels level = {pixels, width * 4, 0};
    GfxTextureObject* texture = GfxTextureObject_Create(&parms, pixels ? &level : nullptr);
    CHECK(texture, "texture");
    return texture;
}

static GfxViewObject* View(GfxTextureObject* texture, u32 mip, u32 mips) {
    const VkImageAspectFlags aspect =
        texture->image.aspect & VK_IMAGE_ASPECT_DEPTH_BIT ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    GfxViewObject* view =
        GfxViewObject_CreateImage(texture, texture->image.format, VK_IMAGE_VIEW_TYPE_2D, aspect, mip, mips, 0, 1);
    CHECK(view, "view");
    return view;
}

enum Compare { ALWAYS, GREATER_EQUAL };

static void States(VulkanContext* context, bool blended, Compare depth, bool writeDepth) {
    GfxVkBlendState blend = {};
    for (VkPipelineColorBlendAttachmentState& target : blend.targets) {
        target.colorWriteMask = 0xF;
        target.blendEnable = blended;  // render states file 126, DebugText's
        target.srcColorBlendFactor = target.srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        target.dstColorBlendFactor = target.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    }
    GfxVkDepthStencilState depthState = {};
    depthState.depthTest = depth != ALWAYS || writeDepth;
    depthState.depthWrite = writeDepth;
    depthState.depthCompare = depth == ALWAYS ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_GREATER_OR_EQUAL;
    GfxVkRasterizerState raster = {};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.depthClip = true;
    GfxBlendObject* b = GfxBlendObject_Get(&blend);
    GfxDepthStencilObject* d = GfxDepthStencilObject_Get(&depthState);
    GfxRasterizerObject* r = GfxRasterizerObject_Get(&raster);
    context->SetStates(b, d, r, 0);
    GfxObject_Release(b);
    GfxObject_Release(d);
    GfxObject_Release(r);
}

static void Area(VulkanContext* context, int width, int height) {
    const int rect[4] = {0, 0, width, height};
    context->device.SetViewport(rect, 0.0f, 1.0f);
    context->device.SetScissor(rect);
}

static GfxSamplerObject* PointSampler() {
    VkSamplerCreateInfo info = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    info.maxLod = VK_LOD_CLAMP_NONE;
    return GfxSamplerObject_Create(&info);
}

static std::vector<u8> Read(VulkanContext* context, GfxTextureObject* texture, u32 level = 0) {
    const VkExtent3D size = GfxVkImage_LevelExtent(&texture->image, level);
    GfxReadBackObject* memory = GfxReadBackObject_Create(size.width * size.height * 4);
    context->device.CopyLevelToBuffer(&texture->image, level, 0, &memory->buffer, 0);
    CHECK(context->EndFrame(), "the frame's end");
    vk.DeviceWaitIdle(gfxVk.device);
    const u8* bytes = (const u8*)memory->buffer.allocation.mapped;
    std::vector<u8> pixels(bytes, bytes + size.width * size.height * 4);
    GfxObject_Release(memory);
    context->BeginFrame();
    return pixels;
}

// DebugText: vs x00000100 puts a position in pixels on the screen, y down; ps x000009a5 is sqrt(texture * colour), with
// the product's own alpha.
struct TextVertex {
    int position[4];
    float texcoord[2];
    u8 color[4];
};

static GfxVertexLayoutObject* TextLayout() {
    GfxVkVertexLayout layout = {};
    layout.attributeCount = 3;
    layout.attributes[0] = {0, 0, VK_FORMAT_R32G32B32A32_SINT, 0};
    layout.attributes[1] = {1, 0, VK_FORMAT_R32G32_SFLOAT, 16};
    layout.attributes[2] = {2, 0, VK_FORMAT_R8G8B8A8_UNORM, 24};
    layout.streamCount = 1;
    layout.streamRate[0] = VK_VERTEX_INPUT_RATE_VERTEX;
    return GfxVertexLayoutObject_Get(&layout);
}

static const u32 kSize = 64;

static int Expected(const u8* texel, const u8* color, const u8* below, u32 channel) {
    const float value = texel[channel] / 255.0f * (color[channel] / 255.0f),
                alpha = texel[3] / 255.0f * (color[3] / 255.0f);
    const float out = channel == 3 ? value : sqrtf(value);
    return (int)lroundf((out * alpha + below[channel] / 255.0f * (1 - alpha)) * 255.0f);
}

// One triangle, the upper left half of a 48x48 square at (8, 8), with a 4x4 texture on it, blended over a cleared
// target; then a second that is changed only through the dynamic buffers the first was drawn from.
static void Triangle(VulkanContext* context) {
    u8 texels[16][4];
    for (u32 i = 0; i < 16; i++) {
        texels[i][0] = (u8)(i * 17);
        texels[i][1] = (u8)(255 - i * 15);
        texels[i][2] = (u8)((i * 73) & 0xFF);
        texels[i][3] = (u8)(i & 1 ? 255 : 128);
    }
    GfxTextureObject* target =
        Texture(VK_FORMAT_R8G8B8A8_UNORM, kSize, kSize, 1, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, nullptr);
    GfxTargetObject* targetView = GfxTargetObject_Create(target, target->image.format, 0, 0, 1);
    GfxTextureObject* texture = Texture(VK_FORMAT_R8G8B8A8_UNORM, 4, 4, 1, 1, VK_IMAGE_USAGE_SAMPLED_BIT, texels);
    GfxViewObject* view = View(texture, 0, 1);
    GfxSamplerObject* sampler = PointSampler();
    GfxBufferObject* vertices = GfxBufferObject_Create(3 * sizeof(TextVertex), true, nullptr);
    GfxBufferObject* constants = GfxBufferObject_CreateConstants(16);
    GfxShaderObject *vs = Shader("x00000100.vso", GFXVK_VS), *ps = Shader("x000009a5.pso", GFXVK_PS);
    const GfxVkShader* vertexShader = vs->shader;
    CHECK(vertexShader->bindingCount == 1, "the vertex shader's bindings: %u", vertexShader->bindingCount);
    GfxVertexLayoutObject* layout = TextLayout();

    const float black[4] = {0, 0, 0, 1};
    context->device.ClearColor(&targetView->target, black);
    context->SetTargets(1, &targetView, nullptr);
    Area(context, kSize, kSize);
    States(context, true, ALWAYS, false);
    context->SetShader(GFXVK_VS, vs);
    context->SetShader(GFXVK_PS, ps);
    context->SetVertexLayout(layout);
    context->device.SetTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
    context->SetVertexBuffer(0, vertices, 0, sizeof(TextVertex));
    context->SetConstantBuffer(GFXVK_VS, 0, constants);
    context->SetView(GFXVK_PS, 0, view);
    context->SetSampler(GFXVK_PS, 0, sampler);
    // what is bound is held
    GfxObject_Release(view);
    GfxObject_Release(texture);

    const u8 colors[2][4] = {{255, 128, 64, 255}, {40, 255, 200, 200}};
    for (u32 draw = 0; draw < 2; draw++) {
        TextVertex* v = (TextVertex*)GfxBufferObject_Map(vertices, true);
        const int corners[2][3][2] = {{{8, 8}, {56, 8}, {8, 56}}, {{8, 8}, {24, 8}, {8, 24}}};
        for (u32 i = 0; i < 3; i++) {
            v[i] = {{corners[draw][i][0], corners[draw][i][1], 0, 1}, {i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f}, {}};
            memcpy(v[i].color, colors[draw], 4);
        }
        float* size = (float*)GfxBufferObject_Map(constants, true);
        // the second draw's scale is another: its triangle lands with its corner at (16, 16)
        const float extent = draw ? kSize / 2.0f : (float)kSize;
        size[0] = extent, size[1] = extent, size[2] = 1.0f / extent, size[3] = 1.0f / extent;
        CHECK(context->Draw(3, 1, 0, 0), "draw %u", draw);
    }
    const std::vector<u8> pixels = Read(context, target);
    u32 wrong = 0, covered = 0;
    for (u32 y = 0; y < kSize; y++) {
        for (u32 x = 0; x < kSize; x++) {
            u8 expected[4] = {0, 0, 0, 255};
            const struct {
                float corner, side;
            } triangles[2] = {{8, 48}, {16, 32}};
            for (u32 draw = 0; draw < 2; draw++) {
                const float u = (x + 0.5f - triangles[draw].corner) / triangles[draw].side,
                            v = (y + 0.5f - triangles[draw].corner) / triangles[draw].side;
                if (u < 0 || v < 0 || u + v >= 1)  // the top left rule: the long side's own pixels are out
                    continue;
                covered++;
                const u8* texel = texels[(u32)(v * 4) * 4 + (u32)(u * 4)];
                u8 out[4];
                for (u32 c = 0; c < 4; c++)
                    out[c] = (u8)Expected(texel, colors[draw], expected, c);
                memcpy(expected, out, 4);
            }
            const u8* got = &pixels[(y * kSize + x) * 4];
            for (u32 c = 0; c < 4; c++)
                if (abs(got[c] - expected[c]) > 1 && wrong++ < 5)
                    CHECK(false, "pixel (%u, %u) channel %u: %u, not %u", x, y, c, got[c], expected[c]);
        }
    }
    CHECK(!wrong, "%u values differ", wrong);
    printf("  %u pixels drawn, all %u compared\n", covered, kSize * kSize);
    context->ReleaseAll();
    GfxObject_Release(target);
    GfxObject_Release(targetView);
    GfxObject_Release(vertices);
    GfxObject_Release(constants);
    GfxObject_Release(vs);
    GfxObject_Release(ps);
    GfxObject_Release(sampler);
}

static GfxVertexLayoutObject* QuadLayout() {
    GfxVkVertexLayout layout = {};
    layout.attributeCount = 1;
    layout.attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
    layout.streamCount = 1;
    layout.streamRate[0] = VK_VERTEX_INPUT_RATE_VERTEX;
    return GfxVertexLayoutObject_Get(&layout);
}

// A post effect (vs x00000ea4, ps x0000326e: desaturation) that reads level 0 of a texture while it draws to level 1 of
// the same one, as mip chains are made.
static void OtherLevel(VulkanContext* context) {
    std::vector<u8> texels(16 * 16 * 4);
    for (u32 i = 0; i < 16 * 16; i++) {
        const u8 color[4] = {(u8)(i & 0xF0), (u8)((i & 15) * 17), 100, 255};
        memcpy(&texels[i * 4], color, 4);
    }
    GfxTextureObject* texture = Texture(VK_FORMAT_R8G8B8A8_UNORM, 16, 16, 2, 1,
                                        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, nullptr);
    GfxVkUpload upload;
    CHECK(GfxVkUpload_Alloc(texels.size(), 16, &upload), "upload");
    memcpy(upload.data, texels.data(), texels.size());
    VkBufferImageCopy part = {};
    part.bufferOffset = upload.offset;
    part.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    part.imageExtent = {16, 16, 1};
    context->device.WriteImage(&texture->image, upload.buffer, 1, &part);
    GfxViewObject* source = View(texture, 0, 1);
    GfxTargetObject* target = GfxTargetObject_Create(texture, texture->image.format, 1, 0, 1);
    GfxSamplerObject* sampler = PointSampler();
    GfxBufferObject* constants = GfxBufferObject_CreateConstants(32);
    static const float corners[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    GfxBufferObject* vertices = GfxBufferObject_Create(sizeof(corners), false, corners);
    // QuadParams scale and move the corners, turning them over: texture coordinates are taken from them as they come.
    // Desaturation by half towards (0.2, 0.4, 0.6)
    const float values[8] = {1, -1, 0, 0, 0.2f, 0.4f, 0.6f, 0.5f};
    memcpy(GfxBufferObject_Map(constants, true), values, sizeof(values));
    GfxShaderObject *vs = Shader("x00000ea4.vso", GFXVK_VS), *ps = Shader("x0000326e.pso", GFXVK_PS);
    context->SetTargets(1, &target, nullptr);
    Area(context, 8, 8);
    States(context, false, ALWAYS, false);
    context->SetShader(GFXVK_VS, vs);
    context->SetShader(GFXVK_PS, ps);
    context->SetVertexLayout(QuadLayout());
    context->device.SetTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP);
    context->SetVertexBuffer(0, vertices, 0, 8);
    context->SetConstantBuffer(GFXVK_VS, 0, constants);
    context->SetConstantBuffer(GFXVK_PS, 0, constants);
    context->SetView(GFXVK_PS, 0, source);
    context->SetSampler(GFXVK_PS, 0, sampler);
    CHECK(context->Draw(4, 1, 0, 0), "draw");
    const std::vector<u8> pixels = Read(context, texture, 1);
    u32 wrong = 0, drawn = 0;
    for (u32 i = 0; i < 64; i++) {
        const u8* got = &pixels[i * 4];
        drawn += got[3] != 0;
        // the pixel's centre is on the corner of four texels: any of them is the nearest
        bool found = false;
        for (u32 t = 0; t < 4; t++) {
            const u8* texel = &texels[(((i >> 3) * 2 + (t >> 1)) * 16 + (i & 7) * 2 + (t & 1)) * 4];
            float linear[3], grey = 0;
            const float weights[3] = {0.3f, 0.59f, 0.11f};
            bool same = true;
            for (u32 c = 0; c < 3; c++) {
                linear[c] = texel[c] / 255.0f * (texel[c] / 255.0f);
                grey += linear[c] * weights[c];
            }
            for (u32 c = 0; c < 3; c++) {
                const float out = sqrtf(linear[c] + 0.5f * (grey * values[4 + c] - linear[c]));
                same &= fabsf(out * 255.0f - got[c]) <= 2.0f;
            }
            found |= same;
        }
        if (!found && wrong++ < 3)
            CHECK(false, "pixel (%u, %u): %u %u %u %u", i & 7, i >> 3, got[0], got[1], got[2], got[3]);
    }
    CHECK(drawn == 64, "%u of 64 pixels drawn", drawn);
    context->ReleaseAll();
    for (GfxObject* object : {(GfxObject*)source, (GfxObject*)target, (GfxObject*)texture, (GfxObject*)sampler,
                              (GfxObject*)constants, (GfxObject*)vertices, (GfxObject*)vs, (GfxObject*)ps})
        GfxObject_Release(object);
}

// The swap chain, in a window without a screen: every present mode, frames in one piece or several, and a new size.
static void SwapChain(VulkanContext* context) {
    const float colors[2][4] = {{0.1f, 0.2f, 0.3f, 1}, {0.3f, 0.2f, 0.1f, 1}};
    const GfxVkPresent modes[4] = {GFXVK_PRESENT_IMMEDIATE, GFXVK_PRESENT_MAILBOX, GFXVK_PRESENT_VSYNC,
                                   GFXVK_PRESENT_IMMEDIATE};
    for (u32 m = 0; m < 4; m++) {
        const u32 width = m == 3 ? 1280 : 640, height = m == 3 ? 720 : 360;
        GfxTextureObject* shown =
            Texture(VK_FORMAT_B8G8R8A8_UNORM, width, height, 1, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, nullptr);
        GfxTargetObject* target = GfxTargetObject_Create(shown, shown->image.format, 0, 0, 1);
        for (u32 i = 0; i < 5; i++) {
            context->device.ClearColor(&target->target, colors[i & 1]);
            if (i % 3 == 2)
                context->Submit();
            CHECK(context->EndFrame(shown, modes[m]) && GfxVk_LastPresented(), "mode %u, frame %u", m, i);
            context->BeginFrame();
        }
        CHECK(gfxVk.swap.extent.width == width && gfxVk.swap.extent.height == height, "the swap chain's size");
        printf("  wanted %u: present mode %d, %u images\n", modes[m], gfxVk.swap.presentMode, gfxVk.swap.imageCount);
        if (modes[m] == GFXVK_PRESENT_VSYNC)
            CHECK(gfxVk.swap.presentMode == VK_PRESENT_MODE_FIFO_KHR, "V-Sync");
        GfxObject_Release(target);
        GfxObject_Release(shown);
    }
}

// One start of the renderer, to its end.
static bool Run(void (*run)(VulkanContext*), bool window, bool withParts, GfxVkPipelineStats* stats) {
    GfxVkInitParms parms = {};
    parms.validation = true;
    parms.presents = window;
    if (!GfxVk_Init(&parms) || (window && !GfxVk_AttachWindow(nullptr))) {
        printf("FAIL start: %s\n", gfxVk.error);
        exit(1);
    }
    gfxVk.pipelineLibraries &= withParts;
    GfxVkPipelines_Start();
    VulkanContext* context = VulkanContext_Create();
    context->BeginFrame();
    run(context);
    const bool hasParts = gfxVk.pipelineLibraries;
    *stats = GfxVkPipelines_Stats();
    context->EndFrame();
    GfxObject_Release(context);
    vk.DeviceWaitIdle(gfxVk.device);
    GfxVkPipelines_Shutdown();
    GfxObjects_Shutdown();
    GfxVk_Shutdown();
    return hasParts;
}

// The same pair of shaders in 48 pipelines, twice: when its shaders have just been loaded, and when the worker threads
// have had time. The pixels are the triangle test's.
static u32 s_lateWaits;
static void ManyPipelines(VulkanContext* context) {
    GfxShaderObject *vs = Shader("x00000100.vso", GFXVK_VS), *ps = Shader("x000009a5.pso", GFXVK_PS);
    static const VkFormat formats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT,
                                       VK_FORMAT_B8G8R8A8_SRGB};
    GfxVkRasterizerState raster = {};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    GfxVkDepthStencilState depth = {};
    GfxBufferObject* vertices = GfxBufferObject_Create(3 * sizeof(TextVertex), true, nullptr);
    GfxDepthStencilObject* depthState = GfxDepthStencilObject_Get(&depth);
    for (u32 time = 0; time < 2; time++) {
        if (time)
            GfxVkPipelines_Wait();
        const u32 before = GfxVkPipelines_Stats().waits;
        for (u32 i = 0; i < 48; i++) {
            GfxTextureObject* image =
                Texture(formats[i % 3], 16, 16, 1, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, nullptr);
            GfxTargetObject* target = GfxTargetObject_Create(image, image->image.format, 0, 0, 1);
            GfxVkBlendState blend = {};
            blend.targets[0].colorWriteMask = 1 + i / 6;
            raster.depthClip = i & 1;
            raster.cullMode = i & 2 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;  // no new pipeline
            GfxBlendObject* blendState = GfxBlendObject_Get(&blend);
            GfxRasterizerObject* rasterState = GfxRasterizerObject_Get(&raster);
            context->SetTargets(1, &target, nullptr);
            Area(context, 16, 16);
            context->SetStates(blendState, depthState, rasterState, 0);
            context->SetShader(GFXVK_VS, vs);
            context->SetShader(GFXVK_PS, i % 5 ? ps : nullptr);
            context->SetVertexLayout(TextLayout());
            context->device.SetTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
            context->SetVertexBuffer(0, vertices, 0, sizeof(TextVertex));
            CHECK(context->Draw(3, 1, 0, 0), "pipeline %u", i);
            context->SetTargets(0, nullptr, nullptr);
            for (GfxObject* object :
                 {(GfxObject*)image, (GfxObject*)target, (GfxObject*)blendState, (GfxObject*)rasterState})
                GfxObject_Release(object);
        }
        s_lateWaits = GfxVkPipelines_Stats().waits - before;
    }
    context->ReleaseAll();
    for (GfxObject* object : {(GfxObject*)vs, (GfxObject*)ps, (GfxObject*)vertices, (GfxObject*)depthState})
        GfxObject_Release(object);
    Triangle(context);
}

// The shaders alone, then time for the worker threads, as while a level loads.
static void ManyAfterLoading(VulkanContext* context) {
    GfxObject_Release(Shader("x00000100.vso", GFXVK_VS));
    GfxObject_Release(Shader("x000009a5.pso", GFXVK_PS));
    GfxVkPipelines_Wait();
    ManyPipelines(context);
}

static void Pipelines() {
    for (bool withParts : {true, false}) {
        remove((std::string(getenv("FC4_VULKAN_FILES")) + "/fc4_vulkan_draws.bin").c_str());
        for (u32 start = 0; start < 3; start++) {
            GfxVkPipelineStats stats;
            const bool hasParts = Run(start == 2 ? ManyAfterLoading : ManyPipelines, false, withParts, &stats);
            printf("  %s, start %u: %u drawn with, %u ahead, %u waits of %.1f ms in all, the longest %.1f\n",
                   hasParts ? "parts" : "no parts", start, stats.used, stats.ahead, stats.waits, stats.waited / 1000.0,
                   stats.longestWait / 1000.0);
            CHECK(stats.used == 49 && stats.lost == 0, "%u pipelines, %u draws lost", stats.used, stats.lost);
            CHECK(s_lateWaits == 0, "%u waits for what was drawn before", s_lateWaits);
            CHECK(start < 2 || stats.waits == 0, "%u waits for what an earlier start drew", stats.waits);
        }
    }
}

int main(int argc, char** argv) {
    static const struct {
        const char* name;
        void (*run)(VulkanContext*);
        bool window;
    } tests[] = {{"triangle", Triangle, false}, {"otherlevel", OtherLevel, false}, {"swapchain", SwapChain, true}};
    if (argc < 3)
        return 2;
    s_folder = argv[1];
    if (!strcmp(argv[2], "pipelines"))
        Pipelines();
    for (const auto& test : tests) {
        GfxVkPipelineStats stats;
        if (!strcmp(test.name, argv[2]))
            Run(test.run, test.window, true, &stats);
    }
    printf("%s: %s\n", argv[2], s_failures ? "FAILED" : "ok");
    return s_failures ? 1 : 0;
}
