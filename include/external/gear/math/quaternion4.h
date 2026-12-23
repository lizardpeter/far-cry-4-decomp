// Gear's quaternion (partial): x, y, z, w with w the real part.
#pragma once
#include <xmmintrin.h>
#include "external/gear/math/vector4.h"

namespace Gear {
template <typename F>
class alignas(16) Quaternion4 {
public:
    F x, y, z, w;

    __forceinline Quaternion4() {}
    __forceinline Quaternion4(F x_, F y_, F z_, F w_) : x(x_), y(y_), z(z_), w(w_) {}

    __forceinline F& operator[](int i) { return (&x)[i]; }
    __forceinline const F& operator[](int i) const { return (&x)[i]; }

    // Applies r first, then this.
    __forceinline Quaternion4 operator*(const Quaternion4& r) const {
        return Quaternion4(x * r.w + w * r.x + y * r.z + -z * r.y, -x * r.z + w * r.y + y * r.w + z * r.x,
                           x * r.y + w * r.z + -y * r.x + z * r.w, -x * r.x + w * r.w + -y * r.y + -z * r.z);
    }

    __forceinline Vector4<F> RotateVector(const Vector4<F>& v) const {
        static const Vector4<F> Two(2, 2, 2, 0);
        static const Vector4<F> OneHalf(F(0.5), F(0.5), F(0.5), F(0.5));
        F dot = x * v.x + (y * v.y + z * v.z);
        F square = w * w;
        return Vector4<F>(((y * v.z - v.y * z) * w + x * dot + (square - OneHalf.x) * v.x) * Two.x,
                          ((z * v.x - v.z * x) * w + y * dot + (square - OneHalf.y) * v.y) * Two.y,
                          ((x * v.y - v.x * y) * w + z * dot + (square - OneHalf.z) * v.z) * Two.z,
                          ((w * v.w - v.w * w) * w + w * dot + (square - OneHalf.w) * v.w) * Two.w);
    }

    // Unit length, by the processor's reciprocal square root estimate and one Newton step.
    __forceinline void Normalize() {
        __m128 q = _mm_load_ps(&x);
        __m128 square = _mm_mul_ps(q, q);
        square = _mm_add_ps(square, _mm_shuffle_ps(square, square, 0x4E));
        square = _mm_add_ps(_mm_shuffle_ps(square, square, 0x11), square);
        __m128 e = _mm_rsqrt_ps(square);
        __m128 step = _mm_sub_ps(_mm_set1_ps(3.0f), _mm_mul_ps(_mm_mul_ps(e, square), e));
        _mm_store_ps(&x, _mm_mul_ps(_mm_mul_ps(step, _mm_mul_ps(_mm_set1_ps(0.5f), e)), q));
    }
};
}
