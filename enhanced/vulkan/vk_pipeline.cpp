// Shaders, state objects and pipelines (vk_commands.h).
//
// Direct3D 11 takes a draw's state as separate objects set one at a time; Vulkan wants one pipeline that already
// contains the shaders, the vertex layout and the blend state, compiled for the target formats in use. Compiling takes
// long enough to be seen, so it is done before the draw where that is possible:
// - what earlier runs drew with is in a file, and compiled as soon as its shaders are loaded;
// - each shader's own part of a pipeline is compiled when the shader is loaded, and a draw links two of them, which is
//   quick; the pipeline as one, which runs faster, follows from a worker thread;
// - what still isn't ready is made by the thread that draws, before anything else, and counted.

#include "vulkan/vk_commands.h"
#include "vulkan/pipeline_slot.h"
#include "vulkan/vk_platform.h"

enum {
    PIPELINE_TABLE = 32768,  // slots, a power of two; filled to at most half
    KNOWN_AT_START = PIPELINE_TABLE / 4,
    UNUSED_RUNS = 20,  // after as many starts of the game without it a pipeline is forgotten
    WAITING_LISTS = 4096,
    MAX_WORKERS = 6,
    QUIET_MS = 5000,  // without work for so long, the workers write the files
};

static GfxVkPipeline* s_pipelines[PIPELINE_TABLE];
static u32 s_pipelineCount;
static GfxVkPipeline* s_waiting[GFXVK_GRAPHICS_STAGES][WAITING_LISTS];  // known ones, by the hash of a missing shader
static volatile char s_lock;  // of the table, the lists and the queues; held for moments only
static GfxVkPipelineStats s_stats;
static bool s_isNew;  // something to write

static const u64 kHashStart = 14695981039346656037ull;

static u64 Hash(const void* data, u64 size, u64 hash = kHashStart) {
    const u8* bytes = (const u8*)data;
    for (; size >= 4; size -= 4, bytes += 4) {
        u32 word;
        __builtin_memcpy(&word, bytes, 4);
        hash = (hash ^ word) * 1099511628211ull;
        hash ^= hash >> 32;
    }
    for (; size; --size)
        hash = (hash ^ *bytes++) * 1099511628211ull;
    return hash ? hash : 1;
}

struct Locked {
    Locked() {
        for (u32 tries = 0; __atomic_test_and_set(&s_lock, __ATOMIC_ACQUIRE); ++tries)
            if (tries > 100)
                GfxVkPlatform_Yield();
    }
    ~Locked() { __atomic_clear(&s_lock, __ATOMIC_RELEASE); }
};

// ---- jobs and the threads that do them ----
enum Priority { USED_BEFORE, LOADED, BETTER, PRIORITIES };

struct Queue {
    GfxVkJob *first, *last;
};
static Queue s_queues[PRIORITIES];
static void* s_threads[MAX_WORKERS];
static u32 s_threadCount;
static void *s_work, *s_done;  // semaphores
static u32 volatile s_waiters, s_unfinished;
static bool volatile s_stops;

static void Run(GfxVkJob* job) {
    job->run(job->of);
    __atomic_store_n(&job->state, GfxVkJob::DONE, __ATOMIC_SEQ_CST);
    if (const u32 waiters = __atomic_load_n(&s_waiters, __ATOMIC_SEQ_CST))
        GfxVkPlatform_Signal(s_done, waiters);
}

static void Enqueue(GfxVkJob* job, Priority priority) {
    if (!s_threadCount)
        return;
    {
        Locked locked;
        if (job->state != GfxVkJob::IDLE)
            return;
        job->state = GfxVkJob::QUEUED;
        job->next = nullptr;
        Queue* queue = &s_queues[priority];
        (queue->last ? queue->last->next : queue->first) = job;
        queue->last = job;
        s_unfinished++;
    }
    GfxVkPlatform_Signal(s_work, 1);
}

// Does it now, or waits for the thread that is at it.
static void Need(GfxVkJob* job) {
    if (__atomic_load_n(&job->state, __ATOMIC_ACQUIRE) == GfxVkJob::DONE)
        return;
    u32 before;
    {
        Locked locked;
        before = job->state;
        if (before < GfxVkJob::RUNNING)
            job->state = GfxVkJob::RUNNING;  // it may stay in its queue: a worker passes it over
        else if (before == GfxVkJob::RUNNING && job->worker)
            GfxVkPlatform_SetUrgent(s_threads[job->worker - 1], true);
    }
    if (before < GfxVkJob::RUNNING)
        return Run(job);
    __atomic_add_fetch(&s_waiters, 1, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&job->state, __ATOMIC_SEQ_CST) != GfxVkJob::DONE)
        GfxVkPlatform_Wait(s_done, 2);  // another waiter may take the signal
    __atomic_sub_fetch(&s_waiters, 1, __ATOMIC_SEQ_CST);
}

static void SaveDescriptions();

static void Report() {
    static GfxVkPipelineStats last;
    const GfxVkPipelineStats now = GfxVkPipelines_Stats();
    if (!memcmp(&now, &last, sizeof(now)))
        return;
    last = now;
    char text[256], *out = text;
    const auto add = [&](const char* words, u32 number) {
        while (*words)
            *out++ = *words++;
        char digits[12];
        u32 count = 0;
        do
            digits[count++] = (char)('0' + number % 10);
        while (number /= 10);
        while (count)
            *out++ = digits[--count];
    };
    add("Vulkan: pipelines drawn with: ", now.used);
    add("; parts and pipelines made ahead: ", now.ahead);
    add("; made while the game waited: ", now.waits);
    add(", ms in all: ", now.waited / 1000);
    add(", the longest: ", now.longestWait / 1000);
    add("; draws lost: ", now.lost);
    *out = 0;
    GfxVkPlatform_Log(text);
}

static void Worker(void* argument) {
    const u32 index = (u32)(u64)argument;
    while (!__atomic_load_n(&s_stops, __ATOMIC_ACQUIRE)) {
        if (!GfxVkPlatform_Wait(s_work, QUIET_MS)) {
            if (index != 0)
                continue;
            Report();
            bool isNew;
            {
                Locked locked;
                isNew = s_isNew && !s_unfinished;
                if (isNew)
                    s_isNew = false;
            }
            if (isNew) {
                SaveDescriptions();
                GfxVk_SavePipelineCache();
            }
            continue;
        }
        GfxVkJob* job = nullptr;
        {
            Locked locked;
            for (Queue& queue : s_queues) {
                job = queue.first;
                if (!job)
                    continue;
                queue.first = job->next;
                if (!queue.first)
                    queue.last = nullptr;
                break;
            }
            if (job && job->state != GfxVkJob::QUEUED) {
                s_unfinished--;
                job = nullptr;
            }
            if (job) {
                job->state = GfxVkJob::RUNNING;
                job->worker = index + 1;
            }
        }
        if (!job)
            continue;
        Run(job);
        Locked locked;  // nobody can have found it running, and make this thread urgent, after this
        GfxVkPlatform_SetUrgent(s_threads[index], false);
        s_unfinished--;
        s_stats.ahead++;
    }
}

void GfxVkPipelines_Wait() {
    while (s_threadCount && __atomic_load_n(&s_unfinished, __ATOMIC_ACQUIRE))
        GfxVkPlatform_Yield();
}

// Counts what the thread that draws has to do or wait for itself.
struct Waiting {
    u64 start = GfxVkPlatform_Microseconds();
    ~Waiting() {
        const u32 time = (u32)(GfxVkPlatform_Microseconds() - start);
        Locked locked;
        s_stats.waits++;
        s_stats.waited += time;
        if (time > s_stats.longestWait)
            s_stats.longestWait = time;
        s_isNew = true;
    }
};

// ---- compiling ----
static bool HasStencil(VkFormat format) {
    return format == VK_FORMAT_D24_UNORM_S8_UINT || format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
           format == VK_FORMAT_D16_UNORM_S8_UINT;
}

static VkShaderStageFlagBits StageBit(GfxVkStage stage) {
    return stage == GFXVK_VS   ? VK_SHADER_STAGE_VERTEX_BIT
           : stage == GFXVK_PS ? VK_SHADER_STAGE_FRAGMENT_BIT
                               : VK_SHADER_STAGE_COMPUTE_BIT;
}

// The sets of the graphics stages; null leaves one open, for a pipeline's part to which it is nothing.
static VkPipelineLayout MakeLayout(VkDescriptorSetLayout vertex, VkDescriptorSetLayout pixel) {
    const VkDescriptorSetLayout sets[GFXVK_GRAPHICS_STAGES] = {vertex, pixel};
    VkPipelineLayoutCreateInfo info = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    if (gfxVk.pipelineLibraries)
        info.flags = VK_PIPELINE_LAYOUT_CREATE_INDEPENDENT_SETS_BIT_EXT;
    info.setLayoutCount = GFXVK_GRAPHICS_STAGES;
    info.pSetLayouts = sets;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    const VkResult result = vk.CreatePipelineLayout(gfxVk.device, &info, nullptr, &layout);
    if (result != VK_SUCCESS)
        GfxVk_SetError("vkCreatePipelineLayout", result);
    return layout;
}

enum : u32 {
    PART_VERTEX_INPUT = VK_GRAPHICS_PIPELINE_LIBRARY_VERTEX_INPUT_INTERFACE_BIT_EXT,
    PART_VERTEX_SHADER = VK_GRAPHICS_PIPELINE_LIBRARY_PRE_RASTERIZATION_SHADERS_BIT_EXT,
    PART_PIXEL_SHADER = VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_SHADER_BIT_EXT,
    PART_OUTPUT = VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_OUTPUT_INTERFACE_BIT_EXT,
    WHOLE = 0,
};

// The whole pipeline, or one part of it, for which only what belongs to that part has to be given.
static VkPipeline Compile(u32 part, const GfxVkPipeline::Description& d, const GfxVkShader* const* shaders,
                          VkPipelineLayout layout) {
    const GfxVkPipelineKey& key = d.key;
    VkPipelineShaderStageCreateInfo stages[GFXVK_GRAPHICS_STAGES];
    u32 stageCount = 0;
    for (u32 i = 0; i < GFXVK_GRAPHICS_STAGES; i++) {
        if (!shaders[i] || (part != WHOLE && part != (i == GFXVK_VS ? PART_VERTEX_SHADER : PART_PIXEL_SHADER)))
            continue;
        stages[stageCount] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stages[stageCount].stage = StageBit((GfxVkStage)i);
        stages[stageCount].module = shaders[i]->module;
        stages[stageCount++].pName = "main";
    }

    VkVertexInputBindingDescription streams[GFXVK_VERTEX_STREAMS];
    for (u32 i = 0; i < d.vertexLayout.streamCount; i++)
        streams[i] = {i, 0, d.vertexLayout.streamRate[i]};  // the stride is set with the buffers
    VkPipelineVertexInputStateCreateInfo vertexInput = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = d.vertexLayout.streamCount;
    vertexInput.pVertexBindingDescriptions = streams;
    vertexInput.vertexAttributeDescriptionCount = d.vertexLayout.attributeCount;
    vertexInput.pVertexAttributeDescriptions = d.vertexLayout.attributes;

    VkPipelineInputAssemblyStateCreateInfo assembly = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = (VkPrimitiveTopology)key.topologyClass;

    VkPipelineViewportStateCreateInfo viewport = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.depthClampEnable = key.depthClamp;
    raster.polygonMode = (VkPolygonMode)key.polygonMode;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = (VkSampleCountFlagBits)key.samples;
    multisample.alphaToCoverageEnable = d.blend.alphaToCoverage;

    const VkPipelineDepthStencilStateCreateInfo depth = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};

    VkPipelineColorBlendAttachmentState targets[GFXVK_MAX_COLOR_TARGETS];
    VkFormat colorFormats[GFXVK_MAX_COLOR_TARGETS];
    for (u32 i = 0; i < key.colorCount; i++) {
        targets[i] = d.blend.targets[gfxVk.enabled.independentBlend ? i : 0];
        colorFormats[i] = (VkFormat)key.colorFormats[i];
    }
    VkPipelineColorBlendStateCreateInfo colorBlend = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = key.colorCount;
    colorBlend.pAttachments = targets;

    static const VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT,           VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_STENCIL_REFERENCE,  VK_DYNAMIC_STATE_BLEND_CONSTANTS,
        VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY, VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE,
        VK_DYNAMIC_STATE_CULL_MODE,          VK_DYNAMIC_STATE_FRONT_FACE,
        VK_DYNAMIC_STATE_DEPTH_BIAS_ENABLE,  VK_DYNAMIC_STATE_DEPTH_BIAS,
        VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE,  VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_COMPARE_OP,   VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE,
        VK_DYNAMIC_STATE_STENCIL_OP,         VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,
        VK_DYNAMIC_STATE_STENCIL_WRITE_MASK};
    VkPipelineDynamicStateCreateInfo dynamic = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = sizeof(dynamicStates) / sizeof(dynamicStates[0]);
    dynamic.pDynamicStates = dynamicStates;

    VkPipelineRenderingCreateInfo rendering = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = key.colorCount;
    rendering.pColorAttachmentFormats = colorFormats;
    rendering.depthAttachmentFormat = (VkFormat)key.depthFormat;
    rendering.stencilAttachmentFormat =
        HasStencil((VkFormat)key.depthFormat) ? (VkFormat)key.depthFormat : VK_FORMAT_UNDEFINED;
    VkGraphicsPipelineLibraryCreateInfoEXT library = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT};
    library.flags = part;

    const bool whole = part == WHOLE;
    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    if (!whole) {
        info.flags = VK_PIPELINE_CREATE_LIBRARY_BIT_KHR;
        rendering.pNext = &library;
    }
    info.stageCount = stageCount;
    info.pStages = stages;
    info.pVertexInputState = whole || part == PART_VERTEX_INPUT ? &vertexInput : nullptr;
    info.pInputAssemblyState = whole || part == PART_VERTEX_INPUT ? &assembly : nullptr;
    info.pViewportState = whole || part == PART_VERTEX_SHADER ? &viewport : nullptr;
    info.pRasterizationState = whole || part == PART_VERTEX_SHADER ? &raster : nullptr;
    info.pMultisampleState = whole || part == PART_OUTPUT ? &multisample : nullptr;
    info.pDepthStencilState = whole || part == PART_PIXEL_SHADER ? &depth : nullptr;
    info.pColorBlendState = whole || part == PART_OUTPUT ? &colorBlend : nullptr;
    info.pDynamicState = &dynamic;
    info.layout = layout;
    VkPipeline pipeline = VK_NULL_HANDLE;
    const VkResult result = vk.CreateGraphicsPipelines(gfxVk.device, gfxVk.pipelineCache, 1, &info, nullptr, &pipeline);
    if (result != VK_SUCCESS) {
        GfxVk_SetError("vkCreateGraphicsPipelines", result);
        return VK_NULL_HANDLE;
    }
    return pipeline;
}

// ---- shaders ----
static void CompileCompute(void* of) {
    GfxVkShader* shader = (GfxVkShader*)of;
    VkComputePipelineCreateInfo info = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    info.stage.module = shader->module;
    info.stage.pName = "main";
    info.layout = shader->layout;
    const VkResult result =
        vk.CreateComputePipelines(gfxVk.device, gfxVk.pipelineCache, 1, &info, nullptr, &shader->compiled[0]);
    if (result != VK_SUCCESS)
        GfxVk_SetError("vkCreateComputePipelines", result);
}

static VkPipeline CompilePart(const GfxVkShader* shader, bool depthClamp) {
    GfxVkPipeline::Description d = {};
    d.key.polygonMode = VK_POLYGON_MODE_FILL;
    d.key.depthClamp = depthClamp;
    const GfxVkShader* shaders[GFXVK_GRAPHICS_STAGES] = {};
    shaders[shader->stage] = shader;
    return Compile(shader->stage == GFXVK_VS ? PART_VERTEX_SHADER : PART_PIXEL_SHADER, d, shaders, shader->layout);
}

static void CompileFirstPart(void* of) {
    GfxVkShader* shader = (GfxVkShader*)of;
    shader->compiled[0] = CompilePart(shader, false);
}

static void CompileClampingPart(void* of) {
    GfxVkShader* shader = (GfxVkShader*)of;
    shader->compiled[1] = CompilePart(shader, true);
}

static bool RunsPerSample(const u32* spirv, u32 wordCount) {
    const u32 opCapability = 17, sampleRateShading = 35;
    for (u32 at = 5; at + 1 < wordCount && (spirv[at] & 0xFFFF) == opCapability; at += 2)
        if (spirv[at + 1] == sampleRateShading)
            return true;
    return false;
}

static bool Complete(GfxVkPipeline* pipeline);

GfxVkShader* GfxVkShader_Create(GfxVkStage stage, const u32* spirv, u32 wordCount, const GfxVkShaderBinding* bindings,
                                u32 bindingCount) {
    if (bindingCount > GFXVK_BINDINGS) {
        GfxVk_SetError("a shader with too many bindings", 0);
        return nullptr;
    }
    GfxVkShader* shader = (GfxVkShader*)GfxVkPlatform_Alloc(sizeof(GfxVkShader));
    if (!shader)
        return nullptr;
    shader->hash = Hash(spirv, wordCount * 4ull);
    shader->stage = stage;
    shader->runsPerSample = stage == GFXVK_PS && RunsPerSample(spirv, wordCount);
    shader->bindingCount = bindingCount;
    VkDescriptorSetLayoutBinding layoutBindings[GFXVK_BINDINGS];
    for (u32 i = 0; i < bindingCount; i++) {
        shader->bindings[i] = bindings[i];
        shader->writes |= bindings[i].binding >= GFXVK_BINDING_UNORDERED;
        layoutBindings[i].binding = bindings[i].binding;
        layoutBindings[i].descriptorType = bindings[i].type;
        layoutBindings[i].descriptorCount = 1;
        layoutBindings[i].stageFlags = StageBit(stage);
        layoutBindings[i].pImmutableSamplers = nullptr;
    }
    VkShaderModuleCreateInfo module = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    module.codeSize = (size_t)wordCount * 4;
    module.pCode = spirv;
    VkResult result = vk.CreateShaderModule(gfxVk.device, &module, nullptr, &shader->module);
    if (result == VK_SUCCESS) {
        VkDescriptorSetLayoutCreateInfo layout = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount = bindingCount;
        layout.pBindings = layoutBindings;
        result = vk.CreateDescriptorSetLayout(gfxVk.device, &layout, nullptr, &shader->setLayout);
    }
    if (result == VK_SUCCESS && stage == GFXVK_CS) {
        VkPipelineLayoutCreateInfo layout = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout.setLayoutCount = 1;
        layout.pSetLayouts = &shader->setLayout;
        result = vk.CreatePipelineLayout(gfxVk.device, &layout, nullptr, &shader->layout);
    }
    if (result != VK_SUCCESS) {
        GfxVk_SetError("creating a shader", result);
        GfxVkShader_Destroy(shader);
        return nullptr;
    }
    shader->jobs[0] = {GfxVkJob::IDLE, stage == GFXVK_CS ? CompileCompute : CompileFirstPart, shader};
    shader->jobs[1] = {GfxVkJob::IDLE, CompileClampingPart, shader};
    if (stage == GFXVK_CS) {
        Enqueue(&shader->jobs[0], LOADED);
        return shader;
    }
    // Pipelines of earlier runs that were waiting for it
    GfxVkPipeline* ready = nullptr;
    {
        Locked locked;
        GfxVkPipeline** link = &s_waiting[stage][shader->hash % WAITING_LISTS];
        while (GfxVkPipeline* pipeline = *link) {
            if (pipeline->description.key.shaders[stage] != shader->hash) {
                link = &pipeline->waiting[stage];
                continue;
            }
            *link = pipeline->waiting[stage];
            pipeline->shaders[stage] = shader;
            pipeline->waiting[stage] = ready;
            ready = pipeline;
        }
    }
    while (ready) {
        GfxVkPipeline* pipeline = ready;
        ready = pipeline->waiting[stage];
        if (Complete(pipeline))
            Enqueue(&pipeline->wholeJob, USED_BEFORE);
    }
    if (gfxVk.pipelineLibraries && !shader->runsPerSample) {
        shader->layout =
            stage == GFXVK_VS ? MakeLayout(shader->setLayout, nullptr) : MakeLayout(nullptr, shader->setLayout);
        Enqueue(&shader->jobs[0], LOADED);
        if (stage == GFXVK_VS && gfxVk.enabled.depthClamp)
            Enqueue(&shader->jobs[1], LOADED);
    }
    return shader;
}

void GfxVkShader_Destroy(GfxVkShader* shader) {
    for (VkPipeline pipeline : shader->compiled)
        vk.DestroyPipeline(gfxVk.device, pipeline, nullptr);
    vk.DestroyPipelineLayout(gfxVk.device, shader->layout, nullptr);
    vk.DestroyDescriptorSetLayout(gfxVk.device, shader->setLayout, nullptr);
    vk.DestroyShaderModule(gfxVk.device, shader->module, nullptr);
    GfxVkPlatform_Free(shader);
}

VkPipeline GfxVkPipeline_GetCompute(const GfxVkShader* shader) {
    GfxVkJob* job = const_cast<GfxVkJob*>(&shader->jobs[0]);
    if (__atomic_load_n(&job->state, __ATOMIC_ACQUIRE) != GfxVkJob::DONE) {
        Waiting waiting;
        Need(job);
    }
    return shader->compiled[0];
}

// ---- state objects ----
template <typename T>
static const T* CreateState(const T* description) {
    T* state = (T*)GfxVkPlatform_Alloc(sizeof(T));
    if (!state)
        return nullptr;
    memcpy(state, description, sizeof(T));
    state->hash = 0;
    state->hash = Hash(state, sizeof(T));
    return state;
}

const GfxVkBlendState* GfxVkBlendState_Create(const GfxVkBlendState* description) {
    return CreateState(description);
}

const GfxVkDepthStencilState* GfxVkDepthStencilState_Create(const GfxVkDepthStencilState* description) {
    return CreateState(description);
}

const GfxVkRasterizerState* GfxVkRasterizerState_Create(const GfxVkRasterizerState* description) {
    return CreateState(description);
}

const GfxVkVertexLayout* GfxVkVertexLayout_Create(const GfxVkVertexLayout* description) {
    return CreateState(description);
}

// ---- pipelines ----
// The parts without shaders are few and quick to make; kept in a list by what they are made of.
struct SmallPart {
    u64 hash;
    VkPipeline pipeline;
};
static SmallPart s_smallParts[1024];
static u32 s_smallPartCount;
static volatile char s_smallPartLock;
static GfxVkShader s_noPixelShader;  // its part and layout, for draws of depth only

static VkPipeline SmallPartOf(const GfxVkPipeline::Description& d, u32 part) {
    const GfxVkPipelineKey& key = d.key;
    u64 hash;
    if (part == PART_VERTEX_INPUT) {
        hash = Hash(&key.topologyClass, sizeof(key.topologyClass), key.vertexLayout ^ kHashStart);
    } else {
        hash = Hash(key.colorFormats, sizeof(key.colorFormats), key.blend ^ kHashStart);
        const u32 others[] = {key.colorCount, key.depthFormat, key.samples};
        hash = Hash(others, sizeof(others), hash);
    }
    while (__atomic_test_and_set(&s_smallPartLock, __ATOMIC_ACQUIRE))
        GfxVkPlatform_Yield();
    VkPipeline found = VK_NULL_HANDLE;
    for (u32 i = 0; i < s_smallPartCount && !found; i++)
        if (s_smallParts[i].hash == hash)
            found = s_smallParts[i].pipeline;
    if (!found && s_smallPartCount < sizeof(s_smallParts) / sizeof(s_smallParts[0])) {
        const GfxVkShader* const none[GFXVK_GRAPHICS_STAGES] = {};
        found = Compile(part, d, none, VK_NULL_HANDLE);
        if (found)
            s_smallParts[s_smallPartCount++] = {hash, found};
    }
    __atomic_clear(&s_smallPartLock, __ATOMIC_RELEASE);
    return found;
}

static void CompileNoPixelShader(void*) {
    s_noPixelShader.layout = MakeLayout(nullptr, gfxVk.emptySetLayout);
    const GfxVkShader* const none[GFXVK_GRAPHICS_STAGES] = {};
    s_noPixelShader.compiled[0] =
        Compile(PART_PIXEL_SHADER, GfxVkPipeline::Description{}, none, s_noPixelShader.layout);
}

static void Offer(GfxVkPipeline* pipeline, VkPipeline made, bool isWhole) {
    Locked locked;
    if (made && (isWhole || !pipeline->pipeline))
        __atomic_store_n(&pipeline->pipeline, made, __ATOMIC_RELEASE);
}

static void CompileWhole(void* of) {
    GfxVkPipeline* pipeline = (GfxVkPipeline*)of;
    pipeline->whole = Compile(WHOLE, pipeline->description, pipeline->shaders, pipeline->layout);
    Offer(pipeline, pipeline->whole, true);
    s_isNew = true;
}

static void Link(void* of) {
    GfxVkPipeline* pipeline = (GfxVkPipeline*)of;
    const GfxVkPipeline::Description& d = pipeline->description;
    const GfxVkShader *vertex = pipeline->shaders[GFXVK_VS], *pixel = pipeline->shaders[GFXVK_PS];
    const VkPipeline parts[] = {SmallPartOf(d, PART_VERTEX_INPUT), vertex->compiled[d.key.depthClamp ? 1 : 0],
                                pixel ? pixel->compiled[0] : s_noPixelShader.compiled[0], SmallPartOf(d, PART_OUTPUT)};
    for (VkPipeline part : parts)
        if (!part)
            return;
    VkPipelineLibraryCreateInfoKHR libraries = {VK_STRUCTURE_TYPE_PIPELINE_LIBRARY_CREATE_INFO_KHR};
    libraries.libraryCount = 4;
    libraries.pLibraries = parts;
    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &libraries;
    info.layout = pipeline->layout;
    const VkResult result =
        vk.CreateGraphicsPipelines(gfxVk.device, gfxVk.pipelineCache, 1, &info, nullptr, &pipeline->linked);
    if (result != VK_SUCCESS)
        return GfxVk_SetError("linking a pipeline", result);
    Offer(pipeline, pipeline->linked, false);
}

static bool CanLink(const GfxVkPipeline* pipeline) {
    return gfxVk.pipelineLibraries && pipeline->description.key.polygonMode == VK_POLYGON_MODE_FILL &&
           (!pipeline->shaders[GFXVK_PS] || !pipeline->shaders[GFXVK_PS]->runsPerSample);
}

// Whether both shaders are there; then it has its layout.
static bool Complete(GfxVkPipeline* pipeline) {
    Locked locked;
    if (pipeline->layout)
        return true;
    for (u32 i = 0; i < GFXVK_GRAPHICS_STAGES; i++)
        if (!pipeline->shaders[i] && pipeline->description.key.shaders[i])
            return false;
    const GfxVkShader* pixel = pipeline->shaders[GFXVK_PS];
    pipeline->layout =
        MakeLayout(pipeline->shaders[GFXVK_VS]->setLayout, pixel ? pixel->setLayout : gfxVk.emptySetLayout);
    return pipeline->layout;
}

static GfxVkPipeline** Find(const GfxVkPipelineKey* key) {
    const u32 mask = PIPELINE_TABLE - 1;
    static_assert(sizeof(*key) == 88);
    u32 slot;
    if constexpr (Simd::wide)
        slot = PipelineSlot::Hash88(key) & mask;
    else
        slot = (u32)Hash(key, sizeof(*key)) & mask;
    while (s_pipelines[slot] && memcmp(&s_pipelines[slot]->description.key, key, sizeof(*key)))
        slot = (slot + 1) & mask;
    return &s_pipelines[slot];
}

static GfxVkPipeline* Add(GfxVkPipeline** slot, const GfxVkPipelineKey* key) {
    if (s_pipelineCount >= PIPELINE_TABLE / 2) {
        GfxVk_SetError("the pipeline table is full", 0);
        return nullptr;
    }
    GfxVkPipeline* pipeline = (GfxVkPipeline*)GfxVkPlatform_Alloc(sizeof(GfxVkPipeline));
    if (!pipeline)
        return nullptr;
    pipeline->description.key = *key;
    pipeline->linkJob = {GfxVkJob::IDLE, Link, pipeline};
    pipeline->wholeJob = {GfxVkJob::IDLE, CompileWhole, pipeline};
    s_pipelineCount++;
    return *slot = pipeline;
}

const GfxVkPipeline* GfxVkPipeline_Get(const GfxVkPipelineKey* key, const GfxVkShader* const* shaders,
                                       const GfxVkVertexLayout* layout, const GfxVkBlendState* blend) {
    GfxVkPipeline* pipeline;
    {
        Locked locked;
        GfxVkPipeline** slot = Find(key);
        pipeline = *slot;
        if (!pipeline) {
            pipeline = Add(slot, key);
            if (!pipeline)
                return nullptr;
            for (u32 i = 0; i < GFXVK_GRAPHICS_STAGES; i++)
                pipeline->shaders[i] = shaders[i];
            if (layout)
                pipeline->description.vertexLayout = *layout;
            pipeline->description.blend = *blend;
            pipeline->description.unusedFor = ~0u;
        }
        if (pipeline->description.unusedFor) {
            pipeline->description.unusedFor = 0;
            s_stats.used++;
            s_isNew = true;
        }
    }
    const bool isTried = __atomic_load_n(&pipeline->wholeJob.state, __ATOMIC_ACQUIRE) == GfxVkJob::DONE;
    if (__atomic_load_n(&pipeline->pipeline, __ATOMIC_ACQUIRE))
        return pipeline;
    if (isTried)
        return nullptr;  // the driver refuses it, and said so once

    Waiting waiting;
    if (!Complete(pipeline))
        return nullptr;
    if (CanLink(pipeline)) {
        const GfxVkShader* pixel = shaders[GFXVK_PS] ? shaders[GFXVK_PS] : &s_noPixelShader;
        Need(const_cast<GfxVkJob*>(&shaders[GFXVK_VS]->jobs[key->depthClamp ? 1 : 0]));
        Need(const_cast<GfxVkJob*>(&pixel->jobs[0]));
        Need(&pipeline->linkJob);
        if (pipeline->pipeline) {
            Enqueue(&pipeline->wholeJob, BETTER);
            return pipeline;
        }
    }
    Need(&pipeline->wholeJob);
    return pipeline->pipeline ? pipeline : nullptr;
}

void GfxVkPipelines_DrawLost() {
    __atomic_add_fetch(&s_stats.lost, 1, __ATOMIC_RELAXED);
}

GfxVkPipelineStats GfxVkPipelines_Stats() {
    Locked locked;
    s_stats.known = s_pipelineCount;
    return s_stats;
}

// ---- the file of pipelines used before ----
static const char s_descriptionsFile[] = "fc4_vulkan_draws.bin";

struct FileHeader {
    u32 magic, version, descriptionSize, count;
    u32 vendor, gpu;  // whose formats they are
    u64 hash;         // of what follows
};

static FileHeader NewHeader(const GfxVkPipeline::Description* descriptions, u32 count) {
    return {0x34434656,
            1,
            sizeof(GfxVkPipeline::Description),
            count,
            gfxVk.properties.vendorID,
            gfxVk.properties.deviceID,
            Hash(descriptions, count * sizeof(GfxVkPipeline::Description))};
}

static void SaveDescriptions() {
    const u32 most = GfxVkPipelines_Stats().known;
    u8* file = (u8*)GfxVkPlatform_Alloc(sizeof(FileHeader) + most * sizeof(GfxVkPipeline::Description));
    if (!file)
        return;
    GfxVkPipeline::Description* descriptions = (GfxVkPipeline::Description*)(file + sizeof(FileHeader));
    u32 count = 0;
    {
        Locked locked;
        for (const GfxVkPipeline* pipeline : s_pipelines)
            if (pipeline && count < most)
                descriptions[count++] = pipeline->description;
    }
    const FileHeader header = NewHeader(descriptions, count);
    memcpy(file, &header, sizeof(header));
    if (count)
        GfxVkPlatform_WriteFile(s_descriptionsFile, file, sizeof(header) + count * sizeof(*descriptions));
    GfxVkPlatform_Free(file);
}

static void LoadDescriptions() {
    u64 size = 0;
    u8* file = (u8*)GfxVkPlatform_ReadFile(s_descriptionsFile, &size);
    if (!file)
        return;
    const FileHeader* header = (const FileHeader*)file;
    const GfxVkPipeline::Description* d = (const GfxVkPipeline::Description*)(file + sizeof(FileHeader));
    bool isGood = size >= sizeof(FileHeader) && (size - sizeof(FileHeader)) / sizeof(*d) == header->count;
    if (isGood) {
        const FileHeader expected = NewHeader(d, header->count);
        isGood = !memcmp(header, &expected, sizeof(expected));
    }
    for (const auto* end = d + (isGood ? header->count : 0); d != end; ++d) {
        const GfxVkPipelineKey& key = d->key;
        if (d->unusedFor >= UNUSED_RUNS || s_pipelineCount >= KNOWN_AT_START || !key.shaders[GFXVK_VS] ||
            key.colorCount > GFXVK_MAX_COLOR_TARGETS || d->vertexLayout.attributeCount > GFXVK_VERTEX_ATTRIBUTES ||
            d->vertexLayout.streamCount > GFXVK_VERTEX_STREAMS)
            continue;
        GfxVkPipeline** slot = Find(&key);
        GfxVkPipeline* pipeline = *slot ? nullptr : Add(slot, &key);
        if (!pipeline)
            continue;
        pipeline->description = *d;
        pipeline->description.unusedFor++;
        for (u32 stage = 0; stage < GFXVK_GRAPHICS_STAGES; stage++) {
            if (!key.shaders[stage])
                continue;
            GfxVkPipeline** list = &s_waiting[stage][key.shaders[stage] % WAITING_LISTS];
            pipeline->waiting[stage] = *list;
            *list = pipeline;
        }
    }
    GfxVkPlatform_Free(file);
}

void GfxVkPipelines_Start() {
    memset(&s_stats, 0, sizeof(s_stats));
    s_stops = s_isNew = false;
    memset(&s_noPixelShader, 0, sizeof(s_noPixelShader));
    s_noPixelShader.jobs[0] = {GfxVkJob::IDLE, CompileNoPixelShader, nullptr};
    LoadDescriptions();
    s_work = GfxVkPlatform_CreateSemaphore();
    s_done = GfxVkPlatform_CreateSemaphore();
    // The game's own threads are on every processor; half of them can spare time for this
    u32 count = GfxVkPlatform_Processors() / 2;
    count = count < 1 ? 1 : count > MAX_WORKERS ? (u32)MAX_WORKERS : count;
    Locked locked;  // the workers look for themselves in the list
    while (s_threadCount < count) {
        s_threads[s_threadCount] = GfxVkPlatform_StartThread(Worker, (void*)(u64)s_threadCount);
        if (!s_threads[s_threadCount])
            break;
        s_threadCount++;
    }
}

void GfxVkPipelines_Shutdown() {
    __atomic_store_n(&s_stops, true, __ATOMIC_RELEASE);
    GfxVkPlatform_Signal(s_work, s_threadCount);
    for (u32 i = 0; i < s_threadCount; i++)
        GfxVkPlatform_JoinThread(s_threads[i]);
    s_threadCount = 0;
    Report();
    SaveDescriptions();
    GfxVkPlatform_DestroySemaphore(s_work);
    GfxVkPlatform_DestroySemaphore(s_done);
    memset(s_queues, 0, sizeof(s_queues));
    memset(s_waiting, 0, sizeof(s_waiting));
    s_unfinished = 0;
    for (GfxVkPipeline*& pipeline : s_pipelines) {
        if (!pipeline)
            continue;
        vk.DestroyPipeline(gfxVk.device, pipeline->linked, nullptr);
        vk.DestroyPipeline(gfxVk.device, pipeline->whole, nullptr);
        vk.DestroyPipelineLayout(gfxVk.device, pipeline->layout, nullptr);
        GfxVkPlatform_Free(pipeline);
        pipeline = nullptr;
    }
    s_pipelineCount = 0;
    for (u32 i = 0; i < s_smallPartCount; i++)
        vk.DestroyPipeline(gfxVk.device, s_smallParts[i].pipeline, nullptr);
    s_smallPartCount = 0;
    vk.DestroyPipeline(gfxVk.device, s_noPixelShader.compiled[0], nullptr);
    vk.DestroyPipelineLayout(gfxVk.device, s_noPixelShader.layout, nullptr);
}
