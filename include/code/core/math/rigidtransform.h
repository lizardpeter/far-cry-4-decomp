// code/core/math/rigidtransform.h (partial): a rotation, then a translation.
#pragma once
#include "code/core/math/vector.h"
#include "external/gear/math/quaternion4.h"

class ndRigidTransform {
public:
    Gear::Quaternion4<float> q;
    ndVec_tpl<float, 3> v;

    __forceinline ndRigidTransform() {}

    // Applies rt first, then this.
    ndRigidTransform operator*(const ndRigidTransform& rt) const;
    const ndRigidTransform& SetInverse();

private:
    __forceinline ndVec_tpl<float, 3> Rotate(const ndVec_tpl<float, 3>& p) const {
        Gear::Vector4<float> r = q.RotateVector(Gear::Vector4<float>(p.x, p.y, p.z, 0));
        return ndVec_tpl<float, 3>(r.x, r.y, r.z);
    }
};

// 18037EF50  code/core/math/rigidtransform.h:80
inline ndRigidTransform ndRigidTransform::operator*(const ndRigidTransform& rt) const {
    ndRigidTransform result;
    result.v = Rotate(rt.v) + v;
    result.q = q * rt.q;
    return result;
}

// 180393EB0  code/core/math/rigidtransform.h:90
inline const ndRigidTransform& ndRigidTransform::SetInverse() {
    float square = (q.x * q.x + q.z * q.z) + (q.y * q.y + q.w * q.w);
    q = Gear::Quaternion4<float>(-q.x / square, -q.y / square, -q.z / square, q.w / square);
    if (v != ndVec_tpl<float, 3>(0, 0, 0))
        v = Rotate(-v);
    return *this;
}
