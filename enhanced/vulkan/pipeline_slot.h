#pragma once
#include "simd/cpu.h"

namespace PipelineSlot {
// Only for the in-memory table. Persistent hashes, file checksums and full key
// equality stay independent of instruction set and of the table's slot order.
__attribute__((target("avx2"))) inline unsigned Hash88(const void* key) {
    using Words = unsigned __attribute__((vector_size(32)));
    const auto* data = static_cast<const unsigned char*>(key);
    Words a, b, c;
    __builtin_memcpy(&a, data, 32);
    __builtin_memcpy(&b, data + 32, 32);
    __builtin_memcpy(&c, data + 56, 32); // last eight words, two also in b
    Words h = a * 0x9e3779b1u + b;
    h = ((h << 13) | (h >> 19)) * 0x85ebca77u + c;
    h ^= h >> 16;
    h *= Words{0x9e3779b1u, 0x85ebca77u, 0xc2b2ae3du, 0x27d4eb2fu,
               0x165667b1u, 0x7feb352du, 0x846ca68bu, 0x94d049bbu};
    const auto halves = __builtin_shufflevector(h, h, 0, 1, 2, 3) + __builtin_shufflevector(h, h, 4, 5, 6, 7);
    unsigned sum = (halves[0] + halves[2]) + (halves[1] + halves[3]);
    sum = (sum ^ (sum >> 16)) * 0x7feb352du;
    return sum ^ (sum >> 15);
}
} // namespace PipelineSlot
