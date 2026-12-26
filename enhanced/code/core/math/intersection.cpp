// P0155. Keep the original 12-byte vectors. Neither endpoint has a padding lane.
#include "code/core/math/aabbox.h"
#include "code/core/math/matrix.h"

namespace SceneBounds {
using Four = float __attribute__((vector_size(16)));
using Vec = ndVec_tpl<float, 3>;
using Matrix = Matrix44_tpl<float>;

inline Four Load(const Vec& v) { return Four{v.x, v.y, v.z, 0}; }
inline Four Axis(const Matrix& m, int i) {
    const auto& row = m.m[i];
    return Four{row.x, row.y, row.z, 0};
}
inline Vec Point(Four v) { return {v[0], v[1], v[2]}; }

// The two entry points add the translation and the projected edges in different
// orders. Preserve each sequence, including the handling of signed zero.
template<bool InPlace>
inline void Project(const CAABBox& source, const Matrix& m, CAABBox& out) {
    const Four origin = Load(source.m_min), size = Load(source.m_max) - origin;
    const Four a = Axis(m, 0), b = Axis(m, 1), c = Axis(m, 2), t = Axis(m, 3);
    const Four x = a * size[0], y = b * size[1], z = c * size[2], zero = {};
    const Four base = a * origin[0] + (b * origin[1] + c * origin[2]) + t;
    Four low, high;
    if constexpr (InPlace) {
        low = (x < zero ? x : zero) + zero + (y < zero ? y : zero) + (z < zero ? z : zero) + base;
        high = (x > zero ? x : zero) + zero + (y > zero ? y : zero) + (z > zero ? z : zero) + base;
    } else {
        low = base + (x < zero ? x : zero) + (y < zero ? y : zero) + (z < zero ? z : zero);
        high = base + (x < zero ? zero : x) + (y < zero ? zero : y) + (z < zero ? zero : z);
    }
    out.m_min = Point(low);
    out.m_max = Point(high);
}

// These member functions have no hidden return storage on x64.
#ifdef _WIN32
void TransformTo(const CAABBox&, const Matrix&, CAABBox&) __asm__("?TransformTo@CAABBox@@QEBAXAEBU?$Matrix44_tpl@M@@AEAV1@@Z");
bool BoundsOverlap(const CAABBox&, const Vec&, float) __asm__("?IsOverlapSphereBounds@CAABBox@@QEBA_NAEBV?$ndVec_tpl@M$02@@M@Z");
#endif

// 1802859A0
void TransformTo(const CAABBox& box, const Matrix& matrix, CAABBox& out) { Project<false>(box, matrix, out); }

// 180302BB0. This test includes contact and accepts an interior center even
// with negative radius. It compares bounds, not distance to the sphere.
bool BoundsOverlap(const CAABBox& box, const Vec& center, float radius) {
    const Four p = Load(center), lo = Load(box.m_min), hi = Load(box.m_max);
    const auto inside = (p > lo) & ~(p >= hi);
    const auto overlap = (p + radius >= lo) & ~(p - radius > hi);
    return (inside[0] & inside[1] & inside[2]) || (overlap[0] & overlap[1] & overlap[2]);
}
} // namespace SceneBounds

// 180235330
void CAABBox::Transform(const Matrix44_tpl<float>& matrix) { SceneBounds::Project<true>(*this, matrix, *this); }

struct CSphere {
    ndVec_tpl<float, 3> center;
    float radius;
};

namespace Overlap {
// 1802C3C90. The exact test excludes tangency.
bool Sphere_AABB(const CSphere& sphere, const CAABBox& box) {
    using namespace SceneBounds;
    const Four p = Load(sphere.center), lo = Load(box.m_min), hi = Load(box.m_max), zero = {};
    const Four delta = p >= lo ? (p > hi ? p - hi : zero) : p - lo;
    const Four d = delta * delta;
    return d[0] + d[1] + d[2] < sphere.radius * sphere.radius;
}
} // namespace Overlap
