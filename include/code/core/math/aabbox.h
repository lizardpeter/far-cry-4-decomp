// The axis-aligned boxes. The path is ours.
#pragma once
#include "code/core/math/vector.h"

template <typename F> struct Matrix44_tpl;

class CAABBox {
public:
    void Transform(const Matrix44_tpl<float>& matrix);  // to the box around the transformed one

    ndVec_tpl<float, 3> m_min;
    ndVec_tpl<float, 3> m_max;
};
FC4_SIZE(CAABBox, 0x18);

class CAABBox2D {
public:
    ndVec_tpl<float, 2> m_min;
    ndVec_tpl<float, 2> m_max;
};
FC4_SIZE(CAABBox2D, 0x10);
