// code/core/math/vector3.h (partial)
#pragma once
#include "code/core/math/math.h"
#include "code/core/math/angle3.h"

struct Plane {
    ndVec_tpl<float, 3> n;
    float d;

    __forceinline Plane() : d(0) {}
};

// Unit length, or unchanged when the length is at most smallestPositiveValue.
template <typename F, int N>
void NormalizeAnyWithEpsilon(ndVec_tpl<F, N>& vec, F smallestPositiveValue);
float CalcAngleBetween(const ndVec_tpl<float, 3>& invA, const ndVec_tpl<float, 3>& invB);
// vec turned about the unit vector axis.
ndVec_tpl<float, 3> GetRotated(const ndVec_tpl<float, 3>& vec, const ndVec_tpl<float, 3>& axis, float angle);
Plane GetPlane(const ndVec_tpl<float, 3>& v0, const ndVec_tpl<float, 3>& v1, const ndVec_tpl<float, 3>& v2);

// 181633670  code/core/math/vector3.h:39
template <typename F, int N>
void NormalizeAnyWithEpsilon(ndVec_tpl<F, N>& vec, F smallestPositiveValue) {
    F length = vec.GetLength();
    if (length > smallestPositiveValue)
        vec = vec * (F(1) / length);
}

// 180081D00  code/core/math/vector3.h:95
inline float CalcAngleBetween(const ndVec_tpl<float, 3>& invA, const ndVec_tpl<float, 3>& invB) {
    float lengths = invA.GetLength() * invB.GetLength();
    if (lengths < 0.01f)
        lengths = 0.01f;
    float cosine = Dot(invA, invB) / lengths;
    if (cosine > 1.0f)
        cosine = 1.0f;
    else if (cosine < -1.0f)
        cosine = -1.0f;
    return acosf(cosine);
}

// 180229D30  code/core/math/vector3.h:112
inline ndVec_tpl<float, 3> GetRotated(const ndVec_tpl<float, 3>& vec, const ndVec_tpl<float, 3>& axis, float angle) {
    float cosine = cosf(angle);
    float sine = sinf(angle);
    ndVec_tpl<float, 3> along = axis * Dot(axis, vec);
    ndVec_tpl<float, 3> across = vec - along;
    return across * cosine + Cross(axis, across) * sine + along;
}

// 180169710  code/core/math/vector3.h:262
inline Plane GetPlane(const ndVec_tpl<float, 3>& v0, const ndVec_tpl<float, 3>& v1, const ndVec_tpl<float, 3>& v2) {
    Plane plane;
    plane.n = Cross(v1 - v0, v0 - v2);
    plane.n.Normalize();
    plane.d = -Dot(plane.n, v0);
    return plane;
}
