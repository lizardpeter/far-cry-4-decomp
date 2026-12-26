// Instantiate the stock template under a distinct name to keep the linker
// from selecting the enhanced specializations as their own reference.
#define Matrix44_tpl StockMatrix
#include "code/core/math/matrix.h"
using M = StockMatrix<float>;

void Reference(float* output, const float* left, const float* right, const float* xyz, const float* rotation) {
    M a, b;
    __builtin_memcpy(static_cast<void*>(a.m), left, 64);
    __builtin_memcpy(static_cast<void*>(b.m), right, 64);
    ndVec_tpl<float, 3> v(xyz[0], xyz[1], xyz[2]);
    auto save = [&](const auto& value) {
        __builtin_memcpy(output, &value, sizeof(value));
        output += sizeof(value) / 4;
    };
    save(a * b);
    M t = a;
    t *= b;
    save(t);
    t = a;
    t *= t;
    save(t);
    save(a.TransformVector(v));
    save(a.TransformPoint(v));
    save(a.TransformPointHomogenous4(v));
    save(a.InvTransformVector(v));
    save(a.InvTransformPoint(v));
    a.TransformPoint(v, v);
    save(v);
    a.SetOrthogonalInverse();
    save(a);
    a.SetFromQuaternion({rotation[0], rotation[1], rotation[2], rotation[3]}, v);
    save(a);
}
