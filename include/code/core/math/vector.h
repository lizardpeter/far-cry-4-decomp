// The engine's small vectors (partial). In the original ndVec_tpl<float, N> derives from Gear::Vector2/3<float>, which
// hold the same N floats.
#pragma once

template <typename F, int N>
class ndVec_tpl;

template <typename F>
class ndVec_tpl<F, 2> {
public:
    F x, y;
};

template <typename F>
class ndVec_tpl<F, 3> {
public:
    F x, y, z;
};

template <typename F>
class ndVec_tpl<F, 4> {
public:
    F x, y, z, w;
};
