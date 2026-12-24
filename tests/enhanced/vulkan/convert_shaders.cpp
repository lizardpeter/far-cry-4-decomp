// Converts compiled Direct3D shaders with enhanced/vulkan/shader_convert.cpp and validates the SPIR-V in this process.
//
//   convert_shaders <corpus> [<folder>]
//
// <corpus> is written by corpus.py: for each shader the length of its name, the length of its bytecode (32 bits each),
// the name, the bytecode. Prints one line a shader, tab separated: name, words of SPIR-V, reason if it failed. With a
// folder, writes each module there as <name>.spv.
#include "vulkan/shader_convert.h"
#include "vulkan/vk_platform.h"

#include <spirv-tools/libspirv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

static std::string Validate(spv_const_context context, spv_const_validator_options options,
                            const ConvertedShader& shader) {
    spv_const_binary_t binary = {shader.spirv, shader.wordCount};
    spv_diagnostic diagnostic = nullptr;
    std::string why;
    if (spvValidateWithOptions(context, options, &binary, &diagnostic) != SPV_SUCCESS) {
        why = "spirv-val: ";
        for (const char* c = diagnostic ? diagnostic->error : "?"; *c && *c != '\n'; ++c)
            why += *c == '\t' ? ' ' : *c;
    }
    spvDiagnosticDestroy(diagnostic);
    return why;
}

int main(int argc, char** argv) {
    FILE* in = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!in)
        return 2;
    spv_context context = spvContextCreate(SPV_ENV_VULKAN_1_3);
    spv_validator_options options = spvValidatorOptionsCreate();
    u32 sizes[2];
    int failed = 0;
    while (fread(sizes, 4, 2, in) == 2) {
        std::string name(sizes[0], 0);
        // One byte off: in an archive's memory a shader can start anywhere.
        std::vector<char> data(sizes[1] + 1);
        if (fread(&name[0], 1, sizes[0], in) != sizes[0] || fread(&data[1], 1, sizes[1], in) != sizes[1])
            return 2;
        ConvertedShader shader;
        std::string why;
        if (!ConvertShader(&data[1], sizes[1], &shader)) {
            why = std::string(shader.error) + " (" + std::to_string(shader.errorDetail) + ")";
        } else {
            why = Validate(context, options, shader);
            if (argc > 2) {
                FILE* out = fopen((std::string(argv[2]) + "/" + name + ".spv").c_str(), "wb");
                if (!out || fwrite(shader.spirv, 4, shader.wordCount, out) != shader.wordCount || fclose(out))
                    return 2;
            }
        }
        printf("%s\t%u\t%s\n", name.c_str(), shader.wordCount, why.c_str());
        failed += !why.empty();
        FreeConvertedShader(&shader);
    }
    spvValidatorOptionsDestroy(options);
    spvContextDestroy(context);
    fclose(in);
    return failed ? 1 : 0;
}
