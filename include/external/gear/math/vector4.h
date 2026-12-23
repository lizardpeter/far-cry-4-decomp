// Gear's four-lane vector (partial). The original wraps __m128 in SSEIntrinsics; only its layout and values matter here.
#pragma once

namespace Gear {
template <typename F>
class alignas(16) Vector4 {
public:
    F x, y, z, w;

    __forceinline Vector4() {}
    __forceinline Vector4(F x_, F y_, F z_, F w_) : x(x_), y(y_), z(z_), w(w_) {}
    __forceinline F& operator[](int i) { return (&x)[i]; }
    __forceinline const F& operator[](int i) const { return (&x)[i]; }
};
}
