#pragma once

namespace Downmix {
// What a stereo speaker gets of a block's six channels: XAudio2's own proportions (0.2945 for the front, and so on; they are
// published with FAudio) times the 3.38844 that the original sets for devices with fewer than four channels. So the front
// passes as it is and everything is as loud as it was.
static const float kStereo[2][6] = {{0.99803f, 0, 0.70541f, 0.30804f, 0.85327f, 0.52367f},
                                    {0, 0.99803f, 0.70541f, 0.30804f, 0.52367f, 0.85327f}};

// Check once at device creation. The freestanding DLL has no compiler CPU dispatch runtime.
inline bool HasAVX2() {
    unsigned a, b, c, d;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
    if (a < 7)
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if ((c & 0x18000000) != 0x18000000) // AVX and OSXSAVE
        return false;
    __asm__("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
    if ((a & 6) != 6) // XMM and YMM state
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
    return (b & 32) != 0;
}

inline void MixScalar(float* to, const float* from, int frames) {
    for (; frames > 0; --frames, from += 6, to += 2)
        for (int c = 0; c < 2; ++c) {
            float v = 0;
            for (int k = 0; k < 6; ++k)
                v += kStereo[c][k] * from[k];
            to[c] = v;
        }
}

__attribute__((target("avx2"))) inline void MixAVX2(float* to, const float* from, int frames) {
    for (; frames >= 4; frames -= 4, from += 24, to += 8) {
        // Three loads cover exactly four frames. Group the front, center/LFE
        // and rear pairs before duplicating each sample for the two speakers.
        using Eight = float __attribute__((vector_size(32)));
        Eight a, b, c;
        __builtin_memcpy(&a, from, 32);
        __builtin_memcpy(&b, from + 8, 32);
        __builtin_memcpy(&c, from + 16, 32);
        const auto front01 = __builtin_shufflevector(a, a, 0, 1, 6, 7);
        const auto front23 = __builtin_shufflevector(b, c, 4, 5, 10, 11);
        const auto center01 = __builtin_shufflevector(a, b, 2, 3, 8, 9);
        const auto center23 = __builtin_shufflevector(b, c, 6, 7, 12, 13);
        const auto rear01 = __builtin_shufflevector(a, b, 4, 5, 10, 11);
        const auto rear23 = __builtin_shufflevector(c, c, 0, 1, 6, 7);
        const Eight samples[] = {
            __builtin_shufflevector(front01, front23, 0, 0, 2, 2, 4, 4, 6, 6),
            __builtin_shufflevector(front01, front23, 1, 1, 3, 3, 5, 5, 7, 7),
            __builtin_shufflevector(center01, center23, 0, 0, 2, 2, 4, 4, 6, 6),
            __builtin_shufflevector(center01, center23, 1, 1, 3, 3, 5, 5, 7, 7),
            __builtin_shufflevector(rear01, rear23, 0, 0, 2, 2, 4, 4, 6, 6),
            __builtin_shufflevector(rear01, rear23, 1, 1, 3, 3, 5, 5, 7, 7)};
        Eight v = {};
        // Preserve the six products and their addition order, including zero weights.
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
        for (int k = 0; k < 6; ++k) {
            const auto x = samples[k];
            float l = kStereo[0][k], r = kStereo[1][k];
            v += x * Eight{l, r, l, r, l, r, l, r};
        }
        __builtin_memcpy(to, &v, 32);
    }
    MixScalar(to, from, frames);
}
} // namespace Downmix
