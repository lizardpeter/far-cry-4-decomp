// P0154. These two static methods have distinct empty-input conventions.
#include "simd/vertex_bounds.h"

void VectorBounds(const void*, int, VertexBounds::Box*) __asm__("?calcAabb@hkAabbUtil@@SAXPEBVhkVector4@@HAEAVhkAabb@@@Z");
void StridedBounds(const float*, int, int, VertexBounds::Box*) __asm__("?calcAabb@hkAabbUtil@@SAXPEBMHHAEAVhkAabb@@@Z");

// 1823DCBB0
void VectorBounds(const void* vertices, int count, VertexBounds::Box* out) {
    *out = VertexBounds::Vectors(vertices, count);
}

// 1823DD060. Even for count zero the original reads the first point.
void StridedBounds(const float* vertices, int count, int stride, VertexBounds::Box* out) {
    *out = VertexBounds::Strided(vertices, count, stride);
}
