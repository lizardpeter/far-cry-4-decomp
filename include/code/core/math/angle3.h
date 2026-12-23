// code/core/math/angle3.h (partial): rotations about x (pitch), y (roll) and z (yaw), applied in that order. Forward is +y.
#pragma once
#include "code/core/math/angle.h"
#include "code/core/math/vector.h"
#include "external/gear/math/quaternion4.h"

FC4_CRT float sinf(float x);
FC4_CRT float cosf(float x);
FC4_CRT float asinf(float x);
FC4_CRT float atan2f(float y, float x);

template <typename F>
struct Matrix44_tpl;

template <typename F>
class ndAngle3 {
public:
    static const ndAngle3 Angle3Zero;

    __forceinline ndAngle3() {}
    __forceinline ndAngle3(F pitch, F roll, F yaw) { Set(pitch, roll, yaw); }
    __forceinline ndAngle3(const ndAngle3& a) { *this = a; }
    __forceinline ndAngle3& operator=(const ndAngle3& a) {
        Set(a.m_angles[0].m_value, a.m_angles[1].m_value, a.m_angles[2].m_value);
        return *this;
    }
    __forceinline void Set(F pitch, F roll, F yaw) {
        m_angles[0].m_value = pitch;
        m_angles[1].m_value = roll;
        m_angles[2].m_value = yaw;
    }

    __forceinline ndAngle<F>& operator[](int i) { return m_angles[i]; }
    __forceinline const ndAngle<F>& operator[](int i) const { return m_angles[i]; }
    __forceinline ndAngle3 operator+(const ndAngle3& a) const {
        return ndAngle3(m_angles[0].m_value + a[0].m_value, m_angles[1].m_value + a[1].m_value,
                        m_angles[2].m_value + a[2].m_value);
    }
    __forceinline ndAngle3 operator-(const ndAngle3& a) const {
        return ndAngle3(m_angles[0].m_value - a[0].m_value, m_angles[1].m_value - a[1].m_value,
                        m_angles[2].m_value - a[2].m_value);
    }
    __forceinline ndAngle3 operator*(F f) const {
        return ndAngle3(m_angles[0].m_value * f, m_angles[1].m_value * f, m_angles[2].m_value * f);
    }
    __forceinline ndAngle3& operator+=(const ndAngle3& a) { return *this = *this + a; }
    __forceinline bool operator!=(const ndAngle3& a) const {
        return m_angles[0].m_value != a[0].m_value || m_angles[1].m_value != a[1].m_value ||
               m_angles[2].m_value != a[2].m_value;
    }

    bool IsZero() const;
    void SetFromDir(const ndVec_tpl<F, 3>& dir);
    void SetFromMatrix(const Matrix44_tpl<F>& m);
    ndVec_tpl<F, 3> ToDir() const;
    Gear::Quaternion4<F> ToQuaternion() const;
    ndVec_tpl<F, 3> RotateVector(const ndVec_tpl<F, 3>& vect) const;
    static ndAngle3 RotateTowards(const ndAngle3& angleFrom, const ndAngle3& angleTo, F speed);
    static ndAngle3 Lerp(F flLambda, const ndAngle3& A, const ndAngle3& B);
    static ndAngle3 Clamp(const ndAngle3 value, const ndAngle3 minValue, const ndAngle3 maxValue);

private:
    ndAngle<F> m_angles[3];
};

// The original's, which some file outside code/core/math defines.
template <>
__declspec(dllimport) const ndAngle3<float> ndAngle3<float>::Angle3Zero;

template <typename F>
bool IsEquivalent(const ndAngle3<F>& angle1, const ndAngle3<F>& angle2);

// 1806FD3C0  code/core/math/angle3.h:215
template <typename F>
bool ndAngle3<F>::IsZero() const {
    return !(ndAbs(m_angles[0].m_value) > F(0.000001)) && !(ndAbs(m_angles[1].m_value) > F(0.000001)) &&
           !(ndAbs(m_angles[2].m_value) > F(0.000001));
}

// 1800810D0  code/core/math/angle3.h:222
template <typename F>
void ndAngle3<F>::SetFromDir(const ndVec_tpl<F, 3>& dir) {
    const F threeHalfPi = F(4.7123889803846899);
    F pitch, yaw;
    if (dir.y == 0 && dir.x == 0) {
        yaw = 0;
        pitch = dir.z > 0 ? ndAngle<F>::HALF_PI : threeHalfPi;
    } else {
        if (dir.x != 0) {
            yaw = atan2f(dir.y, dir.x);
            if (yaw < 0)
                yaw += ndAngle<F>::TWO_PI;
        } else {
            yaw = dir.y > 0 ? ndAngle<F>::HALF_PI : threeHalfPi;
        }
        pitch = atan2f(dir.z, __builtin_sqrtf(dir.x * dir.x + dir.y * dir.y));
        if (pitch < 0)
            pitch += ndAngle<F>::TWO_PI;
    }
    Set(pitch, 0, yaw + threeHalfPi);
}

// 180239410  code/core/math/angle3.h:275
template <typename F>
void ndAngle3<F>::SetFromMatrix(const Matrix44_tpl<F>& m) {
    F sine = -m.m[0].z;
    sine = sine > -1 ? sine : F(-1);
    sine = sine > 1 ? F(1) : sine;
    F roll = asinf(sine);
    m_angles[1].m_value = roll;
    if (ndAbs(ndAbs(roll) - ndAngle<F>::HALF_PI) < F(0.01)) {
        m_angles[0].m_value = 0;
        m_angles[2].m_value = atan2f(-m.m[1].x, m.m[1].y);
    } else {
        m_angles[0].m_value = atan2f(m.m[1].z, m.m[2].z);
        m_angles[2].m_value = atan2f(m.m[0].y, m.m[0].x);
    }
}

// 18044EFE0  code/core/math/angle3.h:343
template <typename F>
ndVec_tpl<F, 3> ndAngle3<F>::ToDir() const {
    F cx = cosf(m_angles[0].m_value), sx = sinf(m_angles[0].m_value);
    F sy = sinf(m_angles[1].m_value);
    F cz = cosf(m_angles[2].m_value), sz = sinf(m_angles[2].m_value);
    return ndVec_tpl<F, 3>(cz * sy * sx - sz * cx, sz * sy * sx + cz * cx, cosf(m_angles[1].m_value) * sx);
}

// 180081380  code/core/math/angle3.h:363
template <typename F>
Gear::Quaternion4<F> ndAngle3<F>::ToQuaternion() const {
    F cx = cosf(m_angles[0].m_value * F(0.5)), sx = sinf(m_angles[0].m_value * F(0.5));
    F cy = cosf(m_angles[1].m_value * F(0.5)), sy = sinf(m_angles[1].m_value * F(0.5));
    F cz = cosf(m_angles[2].m_value * F(0.5)), sz = sinf(m_angles[2].m_value * F(0.5));
    // The original forms sy * sx and cy * cx first for w only.
    return Gear::Quaternion4<F>(cz * cy * sx - sz * sy * cx, cz * sy * cx + sz * cy * sx, sz * cy * cx - cz * sy * sx,
                                sy * sx * sz + cy * cx * cz);
}

// 180084820  code/core/math/angle3.h:408
template <typename F>
ndVec_tpl<F, 3> ndAngle3<F>::RotateVector(const ndVec_tpl<F, 3>& vect) const {
    Gear::Quaternion4<F> q = ToQuaternion();
    Gear::Vector4<F> v = q.RotateVector(Gear::Vector4<F>(vect.x, vect.y, vect.z, 0));
    return ndVec_tpl<F, 3>(v.x, v.y, v.z);
}

// 18046D7E0  code/core/math/angle3.h:436
template <typename F>
ndAngle3<F> ndAngle3<F>::RotateTowards(const ndAngle3& angleFrom, const ndAngle3& angleTo, F speed) {
    ndAngle3 result;
    result[0] = ndAngle<F>::RotateTowards(angleFrom[0], angleTo[0], speed);
    result[1] = ndAngle<F>::RotateTowards(angleFrom[1], angleTo[1], speed);
    result[2] = ndAngle<F>::RotateTowards(angleFrom[2], angleTo[2], speed);
    return result;
}

// 180868940  code/core/math/angle3.h:489
template <typename F>
ndAngle3<F> ndAngle3<F>::Lerp(F flLambda, const ndAngle3& A, const ndAngle3& B) {
    return ndAngle3(ndAngle<F>::Lerp(flLambda, A[0], B[0]).m_value, ndAngle<F>::Lerp(flLambda, A[1], B[1]).m_value,
                    ndAngle<F>::Lerp(flLambda, A[2], B[2]).m_value);
}

// 180AA3F50  code/core/math/angle3.h:496
template <typename F>
ndAngle3<F> ndAngle3<F>::Clamp(const ndAngle3 value, const ndAngle3 minValue, const ndAngle3 maxValue) {
    ndAngle3 result;
    for (int i = 0; i < 3; ++i) {
        F angle = value[i].m_value;
        angle = angle > minValue[i].m_value ? angle : minValue[i].m_value;
        result[i].m_value = maxValue[i].m_value < angle ? maxValue[i].m_value : angle;
    }
    return result;
}

// 180B18890  code/core/math/angle3.h:528
template <typename F>
bool IsEquivalent(const ndAngle3<F>& angle1, const ndAngle3<F>& angle2) {
    return ndAbs(angle1[1].m_value - angle2[1].m_value) + ndAbs(angle1[0].m_value - angle2[0].m_value) +
               ndAbs(angle1[2].m_value - angle2[2].m_value) <
           F(0.000001);
}
