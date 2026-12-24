#include "code/game/pawn/beautifiers/beautifiermaths.h"

FC4_CRT double exp(double x);

// P0033. The original moves by dt / (factor + dt) of the distance a frame, which is what this is for short frames: at
// 30 fps and a factor of 0.1 s it is 5% behind after a tenth of a second.
template <class T>
static __forceinline T Damp(const T& src, const T& dst, float factor, float dt) {
    if (factor <= 0.0f)
        return dst;
    return dst + (src - dst) * (float)exp(-(double)dt / factor);
}

// 180868A20
template <>
ndAngle3<float> BeautifierMaths::DampIIR(ndAngle3<float> src, ndAngle3<float> dst, float factor, float dt) {
    return Damp(src, dst, factor, dt);
}

// 180907220
template <>
ndVec_tpl<float, 3> BeautifierMaths::DampIIR(ndVec_tpl<float, 3> src, ndVec_tpl<float, 3> dst, float factor, float dt) {
    return Damp(src, dst, factor, dt);
}
