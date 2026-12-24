// code/core/math/matrix.h (partial): four rows; a point is a row vector, so rows 0 to 2 are the axes and row 3 the
// translation.
#pragma once
#include "code/core/math/angle3.h"

template <typename F>
struct Matrix44_tpl {
    Gear::Vector4<F> m[4];

    __forceinline Matrix44_tpl() {}
    Matrix44_tpl(const Gear::Quaternion4<F>& q);
    Matrix44_tpl(const Gear::Quaternion4<F>& q, const ndVec_tpl<F, 3>& t);
    __forceinline bool operator==(const Matrix44_tpl& mat) const {
        for (int i = 0; i < 4; ++i) {
            if (!(m[i].x == mat.m[i].x && m[i].y == mat.m[i].y && m[i].z == mat.m[i].z && m[i].w == mat.m[i].w))
                return false;
        }
        return true;
    }

    __forceinline ndVec_tpl<F, 3> GetRow(int i) const { return ndVec_tpl<F, 3>(m[i].x, m[i].y, m[i].z); }
    __forceinline void SetRow(int i, const ndVec_tpl<F, 3>& v) {
        m[i].x = v.x;
        m[i].y = v.y;
        m[i].z = v.z;
    }
    __forceinline void SetIdentity() {
        m[0] = Gear::Vector4<F>(1, 0, 0, 0);
        m[1] = Gear::Vector4<F>(0, 1, 0, 0);
        m[2] = Gear::Vector4<F>(0, 0, 1, 0);
        m[3] = Gear::Vector4<F>(0, 0, 0, 1);
    }

    void SetRotationXYZ44(const ndAngle3<F>& rad, const ndVec_tpl<F, 3>& t);
    void SetRotationZYX44(const ndAngle3<F>& rad, const ndVec_tpl<F, 3>& t);
    // Rotations whose y axis is `at` and z axis `up`. The first vector is kept, the second straightened to it. The
    // translation is left as it was.
    void SetToAlignAtUseUp(const ndVec_tpl<F, 3>& atNormalized, const ndVec_tpl<F, 3>& upNormalized);
    void SetToAlignUpUseAt(const ndVec_tpl<F, 3>& upNormalized, const ndVec_tpl<F, 3>& atNormalized);
    void SetToAlignUpUseLeft(const ndVec_tpl<F, 3>& upNormalized, const ndVec_tpl<F, 3>& leftNormalized);
    // Makes the axes orthogonal and of unit length.
    void NoScale();
    void Invert44();
    // The inverse of a rotation and translation.
    void SetOrthogonalInverse();
    ndVec_tpl<F, 4> TransformPointHomogenous4(const ndVec_tpl<F, 3>& pt) const;
    ndVec_tpl<F, 3> TransformVector(const ndVec_tpl<F, 3>& b) const;
    ndVec_tpl<F, 3> TransformPoint(const ndVec_tpl<F, 3>& b) const;
    void TransformPoint(const ndVec_tpl<F, 3>& b, ndVec_tpl<F, 3>& outV) const;
    // By the transpose: right for a rotation only.
    ndVec_tpl<F, 3> InvTransformVector(const ndVec_tpl<F, 3>& b) const;
    ndVec_tpl<F, 3> InvTransformPoint(const ndVec_tpl<F, 3>& b) const;
    void SetFromQuaternion(const Gear::Quaternion4<F>& q, const ndVec_tpl<F, 3>& t);
    // Applies mat first, then this.
    void operator*=(const Matrix44_tpl& mat);
    Matrix44_tpl operator*(const Matrix44_tpl& mat) const;
};

// A matrix whose z axis is vctDir, at pos. The two-vector form picks the other axes itself.
void GetMatrixFromPosAndNormal(Matrix44_tpl<float>& matResult, const ndVec_tpl<float, 3>& vctDir,
                               const ndVec_tpl<float, 3>& pos);
void GetMatrixFromPosAndNormal(Matrix44_tpl<float>& matResult, const ndVec_tpl<float, 3>& vctDir,
                               const ndVec_tpl<float, 3>& pos, const ndVec_tpl<float, 3>& vctXRef);
template <typename F>
void GetTRSMatrix(Matrix44_tpl<F>& matResultTRS, const ndVec_tpl<F, 3>& scale, const ndAngle3<F>& anglesRadianEuler,
                  const ndVec_tpl<F, 3>& pos);

// 180123D60  code/core/math/matrix.h:336
template <typename F>
void Matrix44_tpl<F>::SetRotationXYZ44(const ndAngle3<F>& rad, const ndVec_tpl<F, 3>& t) {
    F cx = cosf(rad[0].m_value), sx = sinf(rad[0].m_value);
    F cy = cosf(rad[1].m_value), sy = sinf(rad[1].m_value);
    F cz = cosf(rad[2].m_value), sz = sinf(rad[2].m_value);
    m[0] = Gear::Vector4<F>(cz * cy, sz * cy, -sy, 0);
    m[1] = Gear::Vector4<F>(cz * sy * sx - sz * cx, sz * sy * sx + cz * cx, cy * sx, 0);
    m[2] = Gear::Vector4<F>(cz * sy * cx + sz * sx, sz * sy * cx - cz * sx, cy * cx, 0);
    m[3] = Gear::Vector4<F>(t.x, t.y, t.z, 1);
}

// 180B18430  code/core/math/matrix.h:364
template <typename F>
void Matrix44_tpl<F>::SetRotationZYX44(const ndAngle3<F>& rad, const ndVec_tpl<F, 3>& t) {
    F cx = cosf(rad[0].m_value), sx = sinf(rad[0].m_value);
    F cy = cosf(rad[1].m_value), sy = sinf(rad[1].m_value);
    F cz = cosf(rad[2].m_value), sz = sinf(rad[2].m_value);
    m[0] = Gear::Vector4<F>(cz * cy, sy * sx * cz + sz * cx, sz * sx - sy * cx * cz, 0);
    m[1] = Gear::Vector4<F>(-(sz * cy), cz * cx - sy * sx * sz, sy * cx * sz + cz * sx, 0);
    m[2] = Gear::Vector4<F>(sy, -(cy * sx), cy * cx, 0);
    m[3] = Gear::Vector4<F>(t.x, t.y, t.z, 1);
}

// 1814EE7C0  code/core/math/matrix.h:376
template <typename F>
void Matrix44_tpl<F>::SetToAlignAtUseUp(const ndVec_tpl<F, 3>& atNormalized, const ndVec_tpl<F, 3>& upNormalized) {
    ndVec_tpl<F, 3> right = Cross(atNormalized, upNormalized);
    right.Normalize();
    SetRow(0, right);
    SetRow(1, atNormalized);
    SetRow(2, Cross(right, atNormalized));
    m[0].w = m[1].w = m[2].w = 0;
    m[3].w = 1;
}

// 18045BBC0  code/core/math/matrix.h:387
template <typename F>
void Matrix44_tpl<F>::SetToAlignUpUseAt(const ndVec_tpl<F, 3>& upNormalized, const ndVec_tpl<F, 3>& atNormalized) {
    ndVec_tpl<F, 3> right = Cross(atNormalized, upNormalized);
    right.Normalize();
    SetRow(0, right);
    SetRow(1, Cross(upNormalized, right));
    SetRow(2, upNormalized);
    m[0].w = m[1].w = m[2].w = 0;
    m[3].w = 1;
}

// 180247450  code/core/math/matrix.h:398
template <typename F>
void Matrix44_tpl<F>::SetToAlignUpUseLeft(const ndVec_tpl<F, 3>& upNormalized, const ndVec_tpl<F, 3>& leftNormalized) {
    ndVec_tpl<F, 3> at = Cross(upNormalized, leftNormalized);
    at.Normalize();
    SetRow(0, Cross(at, upNormalized));
    SetRow(1, at);
    SetRow(2, upNormalized);
    m[0].w = m[1].w = m[2].w = 0;
    m[3].w = 1;
}

// 1808B3940  code/core/math/matrix.h:419
template <typename F>
void Matrix44_tpl<F>::NoScale() {
    ndVec_tpl<F, 3> x = GetRow(0);
    x.Normalize();
    ndVec_tpl<F, 3> z = Cross(x, GetRow(1));
    z.Normalize();
    ndVec_tpl<F, 3> y = Cross(z, x);
    y.Normalize();
    SetRow(0, x);
    SetRow(1, y);
    SetRow(2, z);
}

// 1801659F0  code/core/math/matrix.h:443
template <typename F>
void Matrix44_tpl<F>::Invert44() {
    const Matrix44_tpl a = *this;
    // Products of the last two columns, then of the first two. Read a.m[row].column with rows 0 to 3.
    F t0 = a.m[2].z * a.m[3].w, t1 = a.m[3].z * a.m[2].w, t2 = a.m[1].z * a.m[3].w, t3 = a.m[3].z * a.m[1].w;
    F t4 = a.m[1].z * a.m[2].w, t5 = a.m[2].z * a.m[1].w, t6 = a.m[0].z * a.m[3].w, t7 = a.m[3].z * a.m[0].w;
    F t8 = a.m[0].z * a.m[2].w, t9 = a.m[2].z * a.m[0].w, t10 = a.m[0].z * a.m[1].w, t11 = a.m[1].z * a.m[0].w;
    m[0].x = (a.m[2].y * t3 + a.m[1].y * t0 + a.m[3].y * t4) - (a.m[2].y * t2 + a.m[1].y * t1 + a.m[3].y * t5);
    m[0].y = (a.m[2].y * t6 + a.m[0].y * t1 + a.m[3].y * t9) - (a.m[2].y * t7 + a.m[0].y * t0 + a.m[3].y * t8);
    m[0].z = (a.m[1].y * t7 + a.m[0].y * t2 + a.m[3].y * t10) - (a.m[1].y * t6 + a.m[0].y * t3 + a.m[3].y * t11);
    m[0].w = (a.m[1].y * t8 + a.m[0].y * t5 + a.m[2].y * t11) - (a.m[1].y * t9 + a.m[0].y * t4 + a.m[2].y * t10);
    m[1].x = (a.m[2].x * t2 + a.m[1].x * t1 + a.m[3].x * t5) - (a.m[2].x * t3 + a.m[1].x * t0 + a.m[3].x * t4);
    m[1].y = (a.m[2].x * t7 + a.m[0].x * t0 + a.m[3].x * t8) - (a.m[2].x * t6 + a.m[0].x * t1 + a.m[3].x * t9);
    m[1].z = (a.m[1].x * t6 + a.m[0].x * t3 + a.m[3].x * t11) - (a.m[1].x * t7 + a.m[0].x * t2 + a.m[3].x * t10);
    m[1].w = (a.m[1].x * t9 + a.m[0].x * t4 + a.m[2].x * t10) - (a.m[1].x * t8 + a.m[0].x * t5 + a.m[2].x * t11);

    t0 = a.m[2].x * a.m[3].y, t1 = a.m[3].x * a.m[2].y, t2 = a.m[1].x * a.m[3].y, t3 = a.m[3].x * a.m[1].y;
    t4 = a.m[1].x * a.m[2].y, t5 = a.m[2].x * a.m[1].y, t6 = a.m[0].x * a.m[3].y, t7 = a.m[3].x * a.m[0].y;
    t8 = a.m[0].x * a.m[2].y, t9 = a.m[2].x * a.m[0].y, t10 = a.m[0].x * a.m[1].y, t11 = a.m[1].x * a.m[0].y;
    m[2].x = (a.m[2].w * t3 + a.m[1].w * t0 + a.m[3].w * t4) - (a.m[2].w * t2 + a.m[1].w * t1 + a.m[3].w * t5);
    m[2].y = (a.m[2].w * t6 + a.m[0].w * t1 + a.m[3].w * t9) - (a.m[2].w * t7 + a.m[0].w * t0 + a.m[3].w * t8);
    m[2].z = (a.m[1].w * t7 + a.m[0].w * t2 + a.m[3].w * t10) - (a.m[1].w * t6 + a.m[0].w * t3 + a.m[3].w * t11);
    m[2].w = (a.m[1].w * t8 + a.m[0].w * t5 + a.m[2].w * t11) - (a.m[1].w * t9 + a.m[0].w * t4 + a.m[2].w * t10);
    m[3].x = (a.m[3].z * t5 + a.m[2].z * t2 + a.m[1].z * t1) - (a.m[3].z * t4 + a.m[1].z * t0 + a.m[2].z * t3);
    m[3].y = (a.m[3].z * t8 + a.m[0].z * t0 + a.m[2].z * t7) - (a.m[3].z * t9 + a.m[2].z * t6 + a.m[0].z * t1);
    m[3].z = (a.m[3].z * t11 + a.m[1].z * t6 + a.m[0].z * t3) - (a.m[3].z * t10 + a.m[0].z * t2 + a.m[1].z * t7);
    m[3].w = (a.m[2].z * t10 + a.m[0].z * t4 + a.m[1].z * t9) - (a.m[2].z * t11 + a.m[1].z * t8 + a.m[0].z * t5);

    F invDet = F(1) / (a.m[0].x * m[0].x + a.m[1].x * m[0].y + a.m[2].x * m[0].z + a.m[3].x * m[0].w);
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            m[row][column] = invDet * m[row][column];
}

// 181388B50  code/core/math/matrix.h:524
template <typename F>
void Matrix44_tpl<F>::SetOrthogonalInverse() {
    const Matrix44_tpl a = *this;
    const ndVec_tpl<F, 3> t = a.GetRow(3);
    m[0] = Gear::Vector4<F>(a.m[0].x, a.m[1].x, a.m[2].x, 0);
    m[1] = Gear::Vector4<F>(a.m[0].y, a.m[1].y, a.m[2].y, 0);
    m[2] = Gear::Vector4<F>(a.m[0].z, a.m[1].z, a.m[2].z, 0);
    m[3] = Gear::Vector4<F>(-Dot(a.GetRow(0), t), -Dot(a.GetRow(1), t), -Dot(a.GetRow(2), t), 1);
}

// 180123C00  code/core/math/matrix.h:555
template <typename F>
ndVec_tpl<F, 4> Matrix44_tpl<F>::TransformPointHomogenous4(const ndVec_tpl<F, 3>& pt) const {
    return ndVec_tpl<F, 4>(pt.x * m[0].x + pt.y * m[1].x + pt.z * m[2].x + m[3].x,
                           pt.x * m[0].y + pt.y * m[1].y + pt.z * m[2].y + m[3].y,
                           pt.x * m[0].z + pt.y * m[1].z + pt.z * m[2].z + m[3].z,
                           pt.x * m[0].w + pt.y * m[1].w + pt.z * m[2].w + m[3].w);
}

// 1801682E0  code/core/math/matrix.h:576
template <typename F>
ndVec_tpl<F, 3> Matrix44_tpl<F>::TransformVector(const ndVec_tpl<F, 3>& b) const {
    return ndVec_tpl<F, 3>(b.x * m[0].x + (b.y * m[1].x + b.z * m[2].x), b.x * m[0].y + (b.y * m[1].y + b.z * m[2].y),
                           b.x * m[0].z + (b.y * m[1].z + b.z * m[2].z));
}

// 180166300  code/core/math/matrix.h:584
template <typename F>
ndVec_tpl<F, 3> Matrix44_tpl<F>::TransformPoint(const ndVec_tpl<F, 3>& b) const {
    return ndVec_tpl<F, 3>(b.x * m[0].x + (b.y * m[1].x + b.z * m[2].x) + m[3].x,
                           b.x * m[0].y + (b.y * m[1].y + b.z * m[2].y) + m[3].y,
                           b.x * m[0].z + (b.y * m[1].z + b.z * m[2].z) + m[3].z);
}

// 180300260  code/core/math/matrix.h:598
template <typename F>
void Matrix44_tpl<F>::TransformPoint(const ndVec_tpl<F, 3>& b, ndVec_tpl<F, 3>& outV) const {
    ndVec_tpl<F, 3> point(b.x * m[0].x + (b.y * m[1].x + b.z * m[2].x) + m[3].x,
                          b.x * m[0].y + (b.y * m[1].y + b.z * m[2].y) + m[3].y,
                          b.x * m[0].z + (b.y * m[1].z + b.z * m[2].z) + m[3].z);
    outV = point;
}

// 180300380  code/core/math/matrix.h:603
template <typename F>
ndVec_tpl<F, 3> Matrix44_tpl<F>::InvTransformVector(const ndVec_tpl<F, 3>& b) const {
    return ndVec_tpl<F, 3>(Dot(GetRow(0), b), Dot(GetRow(1), b), Dot(GetRow(2), b));
}

// 180282670  code/core/math/matrix.h:610
template <typename F>
ndVec_tpl<F, 3> Matrix44_tpl<F>::InvTransformPoint(const ndVec_tpl<F, 3>& b) const {
    ndVec_tpl<F, 3> v = b - GetRow(3);
    return ndVec_tpl<F, 3>(Dot(GetRow(0), v), Dot(GetRow(1), v), Dot(GetRow(2), v));
}

// 180390D70  code/core/math/matrix.h:638
template <typename F>
void Matrix44_tpl<F>::SetFromQuaternion(const Gear::Quaternion4<F>& q, const ndVec_tpl<F, 3>& t) {
    F x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z;
    F xx = q.x * x2, yy = q.y * y2, zz = q.z * z2;
    F xy = q.x * y2, xz = q.x * z2, yz = q.y * z2;
    F wx = q.w * x2, wy = q.w * y2, wz = q.w * z2;
    m[0] = Gear::Vector4<F>(1 - yy - zz, xy + wz, xz - wy, 0);
    m[1] = Gear::Vector4<F>(xy - wz, 1 - xx - zz, yz + wx, 0);
    m[2] = Gear::Vector4<F>(xz + wy, yz - wx, 1 - xx - yy, 0);
    m[3] = Gear::Vector4<F>(t.x, t.y, t.z, 1);
}

// 1801DC4E0  code/core/math/matrix.h:677
template <typename F>
void Matrix44_tpl<F>::operator*=(const Matrix44_tpl& mat) {
    const Matrix44_tpl a = *this, b = mat;
    for (int row = 0; row < 4; ++row) {
        const Gear::Vector4<F>& r = b.m[row];
        for (int i = 0; i < 4; ++i)
            m[row][i] = r.x * a.m[0][i] + r.y * a.m[1][i] + r.z * a.m[2][i] + r.w * a.m[3][i];
    }
}

// 1801214E0  code/core/math/matrix.h:682
template <typename F>
Matrix44_tpl<F> Matrix44_tpl<F>::operator*(const Matrix44_tpl& mat) const {
    Matrix44_tpl result;
    for (int row = 0; row < 4; ++row) {
        const Gear::Vector4<F>& r = mat.m[row];
        for (int i = 0; i < 4; ++i)
            result.m[row][i] = r.x * m[0][i] + r.y * m[1][i] + r.z * m[2][i] + r.w * m[3][i];
    }
    return result;
}

// 18037C0F0  code/core/math/matrix.h:803
template <typename F>
void GetTRSMatrix(Matrix44_tpl<F>& matResultTRS, const ndVec_tpl<F, 3>& scale, const ndAngle3<F>& anglesRadianEuler,
                  const ndVec_tpl<F, 3>& pos) {
    F sx = sinf(anglesRadianEuler[0].m_value), cx = cosf(anglesRadianEuler[0].m_value);
    F sy = sinf(anglesRadianEuler[1].m_value), cy = cosf(anglesRadianEuler[1].m_value);
    F sz = sinf(anglesRadianEuler[2].m_value), cz = cosf(anglesRadianEuler[2].m_value);
    matResultTRS.m[0] = Gear::Vector4<F>(cy * scale.x * cz, cy * scale.x * sz, -sy * scale.x, 0);
    matResultTRS.m[1] = Gear::Vector4<F>((sy * sx * cz - sz * cx) * scale.y, (sy * sx * sz + cz * cx) * scale.y,
                                         cy * sx * scale.y, 0);
    matResultTRS.m[2] = Gear::Vector4<F>((sy * cx * cz + sz * sx) * scale.z, (sy * cx * sz - cz * sx) * scale.z,
                                         cx * scale.z * cy, 0);
    matResultTRS.m[3] = Gear::Vector4<F>(pos.x, pos.y, pos.z, 1);
}
