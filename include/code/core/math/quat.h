// code/core/math/quat.h (partial)
#pragma once
#include "code/core/math/math.h"
#include "code/core/math/matrix.h"

template <typename F>
Gear::Quaternion4<F> ToNormalizedQuaternion(const Matrix44_tpl<F>& mat);
// The matrix must be a rotation: the result is as long as its axes make it.
template <typename F>
Gear::Quaternion4<F> ToQuaternion(const Matrix44_tpl<F>& mat);
// The shortest rotation from _v1 to _v2, of any length. The identity for opposite vectors too.
Gear::Quaternion4<float> QuatFromVectors(const ndVec_tpl<float, 3>& _v1, const ndVec_tpl<float, 3>& _v2);

// 180391300  code/core/math/quat.h:17
template <typename F>
Gear::Quaternion4<F> ToNormalizedQuaternion(const Matrix44_tpl<F>& mat) {
    Gear::Quaternion4<F> q;
    F trace = mat.m[0].x + mat.m[1].y + mat.m[2].z;
    if (trace > 0) {
        q = Gear::Quaternion4<F>(mat.m[1].z - mat.m[2].y, mat.m[2].x - mat.m[0].z, mat.m[0].y - mat.m[1].x, trace + 1);
    } else {
        static int next[3] = {1, 2, 0};
        int i = mat.m[1].y > mat.m[0].x ? 1 : 0;
        if (mat.m[2].z > mat.m[i][i])
            i = 2;
        int j = next[i];
        int k = next[j];
        q[i] = mat.m[i][i] - mat.m[j][j] - mat.m[k][k] + 1;
        q[j] = mat.m[i][j] + mat.m[j][i];
        q[k] = mat.m[i][k] + mat.m[k][i];
        q.w = mat.m[j][k] - mat.m[k][j];
    }
    q.Normalize();
    return q;
}

// 180231320  code/core/math/quat.h:56
template <typename F>
Gear::Quaternion4<F> ToQuaternion(const Matrix44_tpl<F>& mat) {
    const F xx = mat.m[0].x, yy = mat.m[1].y, zz = mat.m[2].z;
    F trace = xx + yy + zz;
    if (trace > 0) {
        F s = __builtin_sqrtf(trace + 1);
        F f = F(0.5) / s;
        return Gear::Quaternion4<F>((mat.m[1].z - mat.m[2].y) * f, (mat.m[2].x - mat.m[0].z) * f,
                                    (mat.m[0].y - mat.m[1].x) * f, s * F(0.5));
    }
    if (xx >= yy && xx >= zz) {
        F s = __builtin_sqrtf(xx - yy - zz + 1);
        F f = s != 0 ? F(0.5) / s : s;
        return Gear::Quaternion4<F>(s * F(0.5), (mat.m[1].x + mat.m[0].y) * f, (mat.m[2].x + mat.m[0].z) * f,
                                    (mat.m[1].z - mat.m[2].y) * f);
    }
    if (yy >= xx && yy >= zz) {
        F s = __builtin_sqrtf(yy - zz - xx + 1);
        F f = s != 0 ? F(0.5) / s : s;
        return Gear::Quaternion4<F>((mat.m[1].x + mat.m[0].y) * f, s * F(0.5), (mat.m[2].y + mat.m[1].z) * f,
                                    (mat.m[2].x - mat.m[0].z) * f);
    }
    if (zz >= xx && zz >= yy) {
        F s = __builtin_sqrtf(zz - xx - yy + 1);
        F f = s != 0 ? F(0.5) / s : s;
        return Gear::Quaternion4<F>((mat.m[2].x + mat.m[0].z) * f, (mat.m[2].y + mat.m[1].z) * f, s * F(0.5),
                                    (mat.m[0].y - mat.m[1].x) * f);
    }
    return Gear::Quaternion4<F>(0, 0, 0, 1);
}

// 1801AC5A0  code/core/math/quat.h:127
inline Gear::Quaternion4<float> QuatFromVectors(const ndVec_tpl<float, 3>& _v1, const ndVec_tpl<float, 3>& _v2) {
    ndVec_tpl<float, 3> v1 = _v1, v2 = _v2;
    v1.Normalize();
    v2.Normalize();
    ndVec_tpl<float, 3> axis = Cross(v1, v2);
    float cosine = Dot(v1, v2);
    if (cosine > 1.0f)
        cosine = 1.0f;
    else if (!(cosine >= -1.0f))
        cosine = -1.0f;
    float angle = acosf(cosine);
    float square = axis.GetSquaredLength();
    if (square == 0.0f)
        return Gear::Quaternion4<float>(0, 0, 0, 1);
    axis = axis * (1.0f / __builtin_sqrtf(square));
    float half = angle * 0.5f;
    float length = __builtin_sqrtf(axis.x * axis.x + (axis.y * axis.y + axis.z * axis.z));
    float f = sinf(half) / length;
    float real = cosf(half);
    if (length == 0.0f)
        return Gear::Quaternion4<float>(0, 0, 0, 1);
    return Gear::Quaternion4<float>(f * axis.x, f * axis.y, f * axis.z, real);
}
