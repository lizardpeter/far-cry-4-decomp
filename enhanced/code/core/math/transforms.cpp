// P0151. Out-of-line matrix operations shared by the scene, cameras and gameplay.
// The reconstruction specifies both the order of the operands and the grouping of each sum.
#include "code/core/math/matrix.h"
#include "simd/cpu.h"

namespace {
using Matrix = Matrix44_tpl<float>;
using Vec = ndVec_tpl<float, 3>;
using Four = float __attribute__((vector_size(16)));
using RowPair = float __attribute__((vector_size(32)));
static_assert(sizeof(Matrix) == 64 && sizeof(Vec) == 12);

inline Four Row(const Matrix& m, int n) {
    Four row;
    __builtin_memcpy(&row, &m.m[n], sizeof(row));
    return row;
}
inline void Store(Matrix& m, int n, Four row) {
    __builtin_memcpy(static_cast<void*>(&m.m[n]), &row, sizeof(row));
}
inline Vec XYZ(Four v) { return {v[0], v[1], v[2]}; }
inline Four Direction(const Matrix& m, Vec v) {
    return v.x * Row(m, 0) + (v.y * Row(m, 1) + v.z * Row(m, 2));
}

struct Axes {
    Four x, y, z;
    explicit Axes(const Matrix& m) {
        const Four a = Row(m, 0), b = Row(m, 1), c = Row(m, 2), zero = {};
        const Four ab = __builtin_shufflevector(a, b, 0, 4, 1, 5);
        const Four cz = __builtin_shufflevector(c, zero, 0, 4, 1, 5);
        const Four hi = __builtin_shufflevector(a, b, 2, 6, 3, 7);
        x = __builtin_shufflevector(ab, cz, 0, 1, 4, 5);
        y = __builtin_shufflevector(ab, cz, 2, 3, 6, 7);
        z = __builtin_shufflevector(hi, c, 0, 1, 6, 7);
        z[3] = 0;
    }
    Four Apply(Vec v) const { return x * v.x + y * v.y + z * v.z; }
};

__attribute__((target("avx2"))) void ProductPairs(Matrix& out, const Matrix& a, const Matrix& b) {
    RowPair rows[4];
#pragma GCC unroll 4
    for (int i = 0; i < 4; ++i) {
        const Four r = Row(a, i);
        rows[i] = __builtin_shufflevector(r, r, 0, 1, 2, 3, 0, 1, 2, 3);
    }
#pragma GCC unroll 2
    for (int i = 0; i < 4; i += 2) {
        RowPair r;
        __builtin_memcpy(&r, &b.m[i], sizeof(r));
        RowPair pair = __builtin_shufflevector(r, r, 0, 0, 0, 0, 4, 4, 4, 4) * rows[0]
                   + __builtin_shufflevector(r, r, 1, 1, 1, 1, 5, 5, 5, 5) * rows[1]
                   + __builtin_shufflevector(r, r, 2, 2, 2, 2, 6, 6, 6, 6) * rows[2]
                   + __builtin_shufflevector(r, r, 3, 3, 3, 3, 7, 7, 7, 7) * rows[3];
        __builtin_memcpy(static_cast<void*>(&out.m[i]), &pair, sizeof(pair));
    }
}

inline void Product(Matrix& out, const Matrix& a, const Matrix& b) {
    // Capture the axes before the first write so m *= m works on both paths.
    if (Simd::wide)
        return ProductPairs(out, a, b);
    const Four x = Row(a, 0), y = Row(a, 1), z = Row(a, 2), w = Row(a, 3);
    for (int i = 0; i < 4; ++i) {
        const Four r = Row(b, i);
        Store(out, i, r[0] * x + r[1] * y + r[2] * z + r[3] * w);
    }
}
} // namespace

// Allow Clang to inline the paired product into both shipping entry points.
#if defined(FC4_ENHANCED) && !defined(FC4_SIMD_EMULATOR)
#define PRODUCT_TARGET __attribute__((target("avx2")))
#else
#define PRODUCT_TARGET
#endif
template <> PRODUCT_TARGET Matrix Matrix::operator*(const Matrix& mat) const {
    Matrix out;
    Product(out, *this, mat);
    return out;
}
template <> PRODUCT_TARGET void Matrix::operator*=(const Matrix& mat) { Product(*this, *this, mat); }

#undef PRODUCT_TARGET

template <> Vec Matrix::TransformVector(const Vec& v) const { return XYZ(Direction(*this, v)); }
template <> Vec Matrix::TransformPoint(const Vec& v) const { return XYZ(Direction(*this, v) + Row(*this, 3)); }
template <> void Matrix::TransformPoint(const Vec& v, Vec& out) const { out = XYZ(Direction(*this, v) + Row(*this, 3)); }
template <> ndVec_tpl<float, 4> Matrix::TransformPointHomogenous4(const Vec& v) const {
    Four p = v.x * Row(*this, 0) + v.y * Row(*this, 1) + v.z * Row(*this, 2) + Row(*this, 3);
    return {p[0], p[1], p[2], p[3]};
}
template <> Vec Matrix::InvTransformVector(const Vec& v) const { return XYZ(Axes(*this).Apply(v)); }
template <> Vec Matrix::InvTransformPoint(const Vec& v) const { return XYZ(Axes(*this).Apply(v - GetRow(3))); }

template <> void Matrix::SetOrthogonalInverse() {
    const Axes axes(*this);
    Four t = -axes.Apply(GetRow(3));
    t[3] = 1;
    Store(*this, 0, axes.x);
    Store(*this, 1, axes.y);
    Store(*this, 2, axes.z);
    Store(*this, 3, t);
}

template <> void Matrix::SetFromQuaternion(const Gear::Quaternion4<float>& q, const Vec& t) {
    const Four xyz{q.x, q.y, q.z, 0}, twice = xyz + xyz;
    const Four squares = xyz * twice, w = q.w * twice;
    const Four products = Four{q.x, q.x, q.y, 0} * Four{twice[1], twice[2], twice[2], 0};
    const Four cross = __builtin_shufflevector(w, w, 2, 1, 0, 3);
    const Four plus = products + cross, minus = products - cross;
    const Four diag = 1.0f - __builtin_shufflevector(squares, squares, 1, 0, 0, 3)
                          - __builtin_shufflevector(squares, squares, 2, 2, 1, 3);
    const Four translation{t.x, t.y, t.z, 1};
    Store(*this, 0, Four{diag[0], plus[0], minus[1], 0});
    Store(*this, 1, Four{minus[0], diag[1], plus[2], 0});
    Store(*this, 2, Four{plus[1], minus[2], diag[2], 0});
    Store(*this, 3, translation);
}
