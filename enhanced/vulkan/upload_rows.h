#pragma once
#include "simd/cpu.h"

namespace UploadRows {
using Size = unsigned long long;
using Byte = unsigned char;

// Padded source, packed upload. No vector load may touch the source padding.
template<unsigned Bytes>
__attribute__((target("avx2"))) inline void Padded(Byte* out, const Byte* src, unsigned rows, Size pitch) {
    for (unsigned y = 0; y < rows; ++y) {
        __builtin_memcpy(out, src + y * pitch, Bytes);
        out += Bytes;
    }
}

inline void Copy(void* dest, const void* data, unsigned bytes, unsigned rows, unsigned depth, Size pitch, Size slicePitch) {
    Byte* out = static_cast<Byte*>(dest);
    const Byte* src = static_cast<const Byte*>(data);
    const Size plane = Size(bytes) * rows;
    if ((pitch == bytes || rows == 1) && (slicePitch == plane || depth == 1)) {
        __builtin_memcpy(out, src, plane * depth);
        return;
    }
    for (unsigned z = 0; z < depth; ++z) {
        const Byte* slice = src + z * slicePitch;
        if (pitch == bytes || rows == 1)
            __builtin_memcpy(out, slice, plane);
        else if (Simd::avx2 && bytes == 32)
            Padded<32>(out, slice, rows, pitch);
        else if (Simd::avx2 && bytes == 64)
            Padded<64>(out, slice, rows, pitch);
        else if (Simd::avx2 && bytes == 96)
            Padded<96>(out, slice, rows, pitch);
        else if (Simd::avx2 && bytes == 128)
            Padded<128>(out, slice, rows, pitch);
        else
            for (unsigned row = 0; row < rows; ++row)
                __builtin_memcpy(out + row * Size(bytes), slice + row * pitch, bytes);
        out += plane;
    }
}
} // namespace UploadRows
