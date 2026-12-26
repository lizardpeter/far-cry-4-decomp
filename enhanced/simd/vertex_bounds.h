#pragma once
#include "simd/cpu.h"

namespace VertexBounds {
using Four = float __attribute__((vector_size(16)));
using Eight = float __attribute__((vector_size(32)));
using Bits = unsigned __attribute__((vector_size(32)));
using Byte = unsigned char;
struct Box { Four low, high; };

inline Four Point(const Byte* p) {
    Four v = {};
    __builtin_memcpy(&v, p, 12);
    return v;
}

inline void Include(Box& box, Four p) {
    // MINPS/MAXPS select the new point on ties and unordered comparisons.
    box.low = box.low < p ? box.low : p;
    box.high = box.high > p ? box.high : p;
}

inline Box OrderedVectors(const Byte* p, int count) {
    Four first;
    __builtin_memcpy(&first, p, 16);
    Box result{first, first};
    for (int i = 1; i < count; ++i) {
        Four next;
        __builtin_memcpy(&next, p + i * 16LL, 16);
        Include(result, next);
    }
    result.low[3] = result.high[3] = 0;
    return result;
}

inline Box Ordered(const Byte* p, int count, int stride) {
    const Four first = Point(p);
    Box result{first, first};
    for (int i = 1; i < count; ++i) {
        p += stride;
        Include(result, Point(p));
    }
    return result;
}

// Eight packed xyz points occupy three registers. With xyzw storage one
// register holds two points. Use two independent pairs to break the min/max
// dependency chain. The strided xyz overload only guarantees twelve bytes.
template<int Stride>
__attribute__((target("avx2"))) inline Box Reduce(const Byte* p, int count) {
    constexpr int groups = Stride == 12 ? 3 : 2, step = 32 * groups / Stride;
    Eight lo[groups], hi[groups];
    Bits special[groups] = {};
    for (int i = 0; i < groups; ++i) {
        lo[i] = Eight{} + __builtin_inff();
        hi[i] = -lo[i];
    }
    int n = 0;
    do {
#ifdef __clang__
#pragma clang loop unroll(full)
#elif defined(__GNUC__)
#pragma GCC unroll 4
#endif
        for (int i = 0; i < groups; ++i) {
            Eight v;
            __builtin_memcpy(&v, p + (long long)n * Stride + i * 32, 32);
            // Reassociating extrema can change the winning NaN or signed zero.
            special[i] |= (Bits)(v != v) | (Bits)((Bits)v == 0x80000000u);
            lo[i] = lo[i] < v ? lo[i] : v;
            hi[i] = hi[i] > v ? hi[i] : v;
        }
        n += step;
    } while (n <= count - step);
    Bits flags = special[0] | special[1];
    if constexpr (Stride == 16) {
        flags[3] = flags[7] = 0; // w is never returned
    } else {
        flags |= special[2];
    }
    if (__builtin_ia32_movmskps256((Eight)flags))
        return Stride == 16 ? OrderedVectors(p, count) : Ordered(p, count, Stride);

    Box result;
    if constexpr (Stride == 16) {
        lo[0] = lo[0] < lo[1] ? lo[0] : lo[1];
        hi[0] = hi[0] > hi[1] ? hi[0] : hi[1];
        const Four a = __builtin_shufflevector(lo[0], lo[0], 0, 1, 2, 3);
        const Four b = __builtin_shufflevector(lo[0], lo[0], 4, 5, 6, 7);
        const Four c = __builtin_shufflevector(hi[0], hi[0], 0, 1, 2, 3);
        const Four d = __builtin_shufflevector(hi[0], hi[0], 4, 5, 6, 7);
        result.low = a < b ? a : b;
        result.high = c > d ? c : d;
        result.low[3] = result.high[3] = 0;
    } else {
        const auto* mins = reinterpret_cast<const Byte*>(lo);
        const auto* maxs = reinterpret_cast<const Byte*>(hi);
        result = {Point(mins), Point(maxs)};
        for (int i = 1; i < step; ++i) {
            const Four a = Point(mins + 12 * i), b = Point(maxs + 12 * i);
            result.low = result.low < a ? result.low : a;
            result.high = result.high > b ? result.high : b;
        }
    }
    for (; n < count; ++n)
        Include(result, Point(p + (long long)n * Stride));
    return result;
}

inline Box Vectors(const void* data, int count) {
    if (!count) {
        // Havok's empty box uses a specific sentinel, including its w lanes.
        using Words = unsigned __attribute__((vector_size(16)));
        const Words value{0x7f7fffee, 0x7f7fffee, 0x7f7fffee, 0x7f7fffee};
        return {(Four)value, -(Four)value};
    }
    const auto* p = static_cast<const Byte*>(data);
    return Simd::avx2 && count >= 64 ? Reduce<16>(p, count) : OrderedVectors(p, count);
}

inline Box Strided(const void* data, int count, int stride) {
    const auto* p = static_cast<const Byte*>(data);
    return Simd::avx2 && stride == 12 && count >= 128 ? Reduce<12>(p, count) : Ordered(p, count, stride);
}
} // namespace VertexBounds
