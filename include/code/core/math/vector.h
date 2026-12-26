// The engine's small vectors (partial). In the original ndVec_tpl<float, N> derives from Gear::Vector2/3/4<float>, which
// hold the same N floats.
#pragma once
#include "fc4.h"
#include "external/gear/math/vector4.h"

template <typename F, int N>
class ndVec_tpl;

template <typename F>
class ndVec_tpl<F, 2> {
public:
    F x, y;

    __forceinline ndVec_tpl() = default;
    __forceinline ndVec_tpl(F x_, F y_) : x(x_), y(y_) {}
    // The nontrivial copy keeps by-value parameters indirect in the PC ABI (180036880).
    __forceinline ndVec_tpl(const ndVec_tpl& other) : x(other.x), y(other.y) {}
    __forceinline ndVec_tpl& operator=(const ndVec_tpl&) = default;
};

template <typename F>
class ndVec_tpl<F, 3> {
public:
    F x, y, z;

    __forceinline ndVec_tpl() {}
    __forceinline ndVec_tpl(F x_, F y_, F z_) : x(x_), y(y_), z(z_) {}

    __forceinline ndVec_tpl operator+(const ndVec_tpl& v) const { return ndVec_tpl(x + v.x, y + v.y, z + v.z); }
    __forceinline ndVec_tpl operator-(const ndVec_tpl& v) const { return ndVec_tpl(x - v.x, y - v.y, z - v.z); }
    __forceinline ndVec_tpl operator-() const { return ndVec_tpl(-x, -y, -z); }
    __forceinline ndVec_tpl operator*(F f) const { return ndVec_tpl(x * f, y * f, z * f); }
    __forceinline ndVec_tpl& operator+=(const ndVec_tpl& v) {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }
    __forceinline F GetSquaredLength() const { return x * x + y * y + z * z; }
    __forceinline F GetLength() const { return __builtin_sqrtf(GetSquaredLength()); }
    __forceinline void Normalize() { *this = *this * (F(1) / GetLength()); }
    // The original compares with an inline operator== (180020DA0) and negates it here.
    __forceinline bool operator!=(const ndVec_tpl& v) const { return x != v.x || y != v.y || z != v.z; }
    bool operator==(const ndVec_tpl& Operand) const;
};

template <typename F>
class ndVec_tpl<F, 4> : public Gear::Vector4<F> {
public:
    __forceinline ndVec_tpl() {}
    __forceinline ndVec_tpl(F x_, F y_, F z_, F w_) : Gear::Vector4<F>(x_, y_, z_, w_) {}
};

template <typename F>
__forceinline F Dot(const ndVec_tpl<F, 3>& a, const ndVec_tpl<F, 3>& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
template <typename F>
__forceinline ndVec_tpl<F, 3> Cross(const ndVec_tpl<F, 3>& a, const ndVec_tpl<F, 3>& b) {
    return ndVec_tpl<F, 3>(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// 180020DA0  code/core/math/vector.h:97
template <typename F>
bool ndVec_tpl<F, 3>::operator==(const ndVec_tpl& Operand) const {
    return x == Operand.x && y == Operand.y && z == Operand.z;
}
