#pragma once
#include "simd/cpu.h"

namespace BinkInverse {
using Row = unsigned __attribute__((vector_size(32)));
using Signed = int __attribute__((vector_size(32)));
using Shorts = short __attribute__((vector_size(16)));
using Bytes = unsigned char __attribute__((vector_size(8)));

// Each lane is one independent transform. Preserve the decoder's modulo-2^32
// arithmetic even on damaged streams. Only the shift in Times is signed.
__attribute__((target("avx2"), always_inline)) inline Row Times(Row a, int b) {
    return (Row)((Signed)(a * (unsigned)b) >> 11);
}
__attribute__((target("avx2"), always_inline)) inline void Pass(Row* c) {
    const Row sum04 = c[0] + c[4], dif04 = c[0] - c[4], sum26 = c[2] + c[6];
    const Row odd26 = Times(c[2] - c[6], 0xB50) - sum26;
    const Row e0 = sum04 + sum26, e3 = sum04 - sum26, e1 = dif04 + odd26, e2 = dif04 - odd26;
    const Row sum35 = c[3] + c[5], dif53 = c[5] - c[3], sum17 = c[1] + c[7], dif17 = c[1] - c[7];
    const Row o0 = sum17 + sum35, mid = Times(dif17 + dif53, 0xEC8);
    const Row o1 = Times(dif53, -0x14E8) - o0 + mid;
    const Row o2 = Times(sum17 - sum35, 0xB50) - o1;
    const Row o3 = Times(dif17, 0x8A9) - mid + o2;
    c[0] = e0 + o0;
    c[1] = e1 + o1;
    c[2] = e2 + o2;
    c[3] = e3 - o3;
    c[4] = e3 + o3;
    c[5] = e2 - o2;
    c[6] = e1 - o1;
    c[7] = e0 - o0;
}

__attribute__((target("avx2"), always_inline)) inline void Transpose(Row* r) {
    Row pairs[8], quads[8];
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
    for (int k = 0; k < 8; k += 2) {
        pairs[k] = __builtin_shufflevector(r[k], r[k+1], 0, 8, 1, 9, 4, 12, 5, 13);
        pairs[k+1] = __builtin_shufflevector(r[k], r[k+1], 2, 10, 3, 11, 6, 14, 7, 15);
    }
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
    for (int j = 0; j < 4; ++j) {
        const int k = (j & 1) + (j & 2) * 2;
        int i = (k & 4) + 2 * (k & 1);
        quads[i] = __builtin_shufflevector(pairs[k], pairs[k+2], 0, 1, 8, 9, 4, 5, 12, 13);
        quads[i+1] = __builtin_shufflevector(pairs[k], pairs[k+2], 2, 3, 10, 11, 6, 7, 14, 15);
    }
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
    for (int k = 0; k < 4; ++k) {
        r[k] = __builtin_shufflevector(quads[k], quads[k+4], 0, 1, 2, 3, 8, 9, 10, 11);
        r[k+4] = __builtin_shufflevector(quads[k], quads[k+4], 4, 5, 6, 7, 12, 13, 14, 15);
    }
}

__attribute__((target("avx2"))) inline void Decode(const short* c, const int* quant, unsigned char* out) {
    Row r[8];
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
    for (int i = 0; i < 8; ++i) {
        Shorts values;
        Row factors;
        __builtin_memcpy(&values, c + i * 8, 16);
        __builtin_memcpy(&factors, quant + i * 8, 32);
        Row product = __builtin_convertvector(values, Row) * factors;
        r[i] = (Row)((Signed)product >> 11);
    }
    Pass(r);
    Transpose(r);
    Pass(r);
    Transpose(r);
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
    for (int i = 0; i < 8; ++i) {
        Bytes pixels = __builtin_convertvector((r[i] + 0x7Fu) >> 8, Bytes);
        __builtin_memcpy(out + i * 8, &pixels, 8);
    }
}
} // namespace BinkInverse
