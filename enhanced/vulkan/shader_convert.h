// The game's compiled Direct3D shaders (DXBC, shader models 4.0 to 5.0; vertex, pixel and compute, all the game has)
// as SPIR-V 1.6 for Vulkan 1.3, with its registers at the bindings of vk_commands.h. docs/vulkan.md says how each part
// is carried over. What it doesn't know it refuses with a reason.
#pragma once

#include "vulkan/vk_commands.h"

struct ConvertedShader {
    GfxVkStage stage;
    u32* spirv;  // FreeConvertedShader
    u32 wordCount;
    u32 bindingCount;
    GfxVkShaderBinding bindings[GFXVK_BINDINGS];
    // Registers between stages (a register is a location): which are there, and which are carried as integers. A
    // pixel shader's must agree with the vertex shader's it is drawn with.
    u32 inputs, integerInputs;
    u32 outputs, integerOutputs;
    const char* error;  // why it failed, or null
    u32 errorDetail;    // the opcode or value it failed on
};

bool ConvertShader(const void* container, u32 size, ConvertedShader* out);  // from any address
void FreeConvertedShader(ConvertedShader* shader);

// A vertex shader's inputs, from its container: the register (so the location) of the one with a name and index, or -1,
// and its type, 1 unsigned, 2 signed, 3 float; and how many the vertex buffers must give, not counting the ones the
// hardware makes (vertex id, ...).
int Dxbc_InputRegister(const void* container, u32 size, const char* name, u32 index, u32* type = nullptr);
u32 Dxbc_InputCount(const void* container, u32 size);
