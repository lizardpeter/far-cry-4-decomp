#pragma once
#include "simd/cpu.h"

namespace Occlusion {
using Word = unsigned;
constexpr int Tiles = 512, PerTile = 16, Count = Tiles * PerTile;

// The original compares unsigned depth encodings, including all high bits.
// Zero or one registered input means depth is already in the output buffer.
inline void Scalar(const Word* a, const Word* b, Word* depth, Word* low, Word* high) {
    if (b)
        for (int i = 0; i < Count; ++i)
            depth[i] = a[i] < b[i] ? a[i] : b[i];
    if (!low)
        return;
    for (int t = 0; t < Tiles; ++t) {
        Word lo = depth[t * PerTile], hi = lo;
        for (int j = 1; j < PerTile; ++j) {
            const Word d = depth[t * PerTile + j];
            lo = d < lo ? d : lo;
            hi = d > hi ? d : hi;
        }
        low[t] = lo;
        high[t] = hi;
    }
}

using Eight = Word __attribute__((vector_size(32)));
__attribute__((target("avx2"), always_inline)) inline Eight Load(const Word* p) {
    Eight v;
    __builtin_memcpy(&v, p, sizeof(v));
    return v;
}

template<bool Merge, bool Summarize>
__attribute__((target("avx2"))) inline void Wide(const Word* a, const Word* b, Word* depth, Word* low, Word* high) {
    for (int t = 0; t < Tiles; ++t) {
        const int i = PerTile * t;
        Eight x = Load(a + i), y = Load(a + i + 8);
        if constexpr (Merge) {
            const Eight u = Load(b + i), v = Load(b + i + 8);
            x = x < u ? x : u;
            y = y < v ? y : v;
            __builtin_memcpy(depth + i, &x, sizeof(x));
            __builtin_memcpy(depth + i + 8, &y, sizeof(y));
        }
        if constexpr (Summarize) {
            // Reduce the two halves while they're still in registers.
            Eight lo = x < y ? x : y, hi = x > y ? x : y;
            Eight l = __builtin_shufflevector(lo, lo, 4, 5, 6, 7, 0, 1, 2, 3);
            Eight h = __builtin_shufflevector(hi, hi, 4, 5, 6, 7, 0, 1, 2, 3);
            lo = lo < l ? lo : l;
            hi = hi > h ? hi : h;
            l = __builtin_shufflevector(lo, lo, 2, 3, 0, 1, 6, 7, 4, 5);
            h = __builtin_shufflevector(hi, hi, 2, 3, 0, 1, 6, 7, 4, 5);
            lo = lo < l ? lo : l;
            hi = hi > h ? hi : h;
            low[t] = lo[0] < lo[1] ? lo[0] : lo[1];
            high[t] = hi[0] > hi[1] ? hi[0] : hi[1];
        }
    }
}

inline void Run(const Word* a, const Word* b, Word* depth, Word* low, Word* high) {
    if (!Simd::wide)
        return Scalar(a, b, depth, low, high);
    if (!b)
        return Wide<false, true>(depth, nullptr, depth, low, high);
    if (!low)
        return Wide<true, false>(a, b, depth, nullptr, nullptr);
    Wide<true, true>(a, b, depth, low, high);
}
} // namespace Occlusion
