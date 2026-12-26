// P0152. The originals are inline in rigidtransform.h. Keep the x64 member
// calling convention explicit here (this, return storage, right operand).
#include "code/core/math/rigidtransform.h"

namespace {
using Four = float __attribute__((vector_size(16)));
using Vec = ndVec_tpl<float, 3>;
using Rigid = ndRigidTransform;
using Quat = Gear::Quaternion4<float>;
static_assert(sizeof(Rigid) == 32 && __builtin_offsetof(Rigid, v) == 16);

inline Four Rotate(const Quat& q, Vec v) {
    const Four a{q.x, q.y, q.z, 0}, b{v.x, v.y, v.z, 0};
    const Four yz = __builtin_shufflevector(a, a, 1, 2, 0, 3);
    const Four zx = __builtin_shufflevector(a, a, 2, 0, 1, 3);
    const Four cross = yz * __builtin_shufflevector(b, b, 2, 0, 1, 3)
                     - __builtin_shufflevector(b, b, 1, 2, 0, 3) * zx;
    const Four p = a * b;
    const float dot = p[0] + (p[1] + p[2]);
    return (cross * q.w + a * dot + (q.w * q.w - 0.5f) * b) * 2.0f;
}

inline Quat Compose(const Quat& q, const Quat& r) {
    const Four a = Four{q.x, -q.x, q.x, -q.x} * Four{r.w, r.z, r.y, r.x};
    const Four b = q.w * Four{r.x, r.y, r.z, r.w};
    const Four c = Four{q.y, q.y, -q.y, -q.y} * Four{r.z, r.w, r.x, r.y};
    const Four d = Four{-q.z, q.z, q.z, -q.z} * Four{r.y, r.x, r.w, r.z};
    const Four result = a + b + c + d;
    return {result[0], result[1], result[2], result[3]};
}
} // namespace

#ifdef _WIN32
Rigid* RigidProduct(const Rigid*, Rigid*, const Rigid*) __asm__("??DndRigidTransform@@QEBA?AV0@AEBV0@@Z");
const Rigid* RigidInverse(Rigid*) __asm__("?SetInverse@ndRigidTransform@@QEAAAEBV1@XZ");
#endif

Rigid* RigidProduct(const Rigid* a, Rigid* out, const Rigid* b) {
    const Four v = Rotate(a->q, b->v) + Four{a->v.x, a->v.y, a->v.z, 0};
    out->q = Compose(a->q, b->q);
    out->v = {v[0], v[1], v[2]};
    return out;
}

const Rigid* RigidInverse(Rigid* self) {
    Quat& q = self->q;
    const Four v{q.x, q.y, q.z, q.w}, p = v * v;
    const float square = (p[0] + p[2]) + (p[1] + p[3]);
    const Four inv = Four{-q.x, -q.y, -q.z, q.w} / square;
    q = {inv[0], inv[1], inv[2], inv[3]};
    if (self->v != Vec(0, 0, 0)) {
        const Four t = Rotate(q, -self->v);
        self->v = {t[0], t[1], t[2]};
    }
    return self;
}
