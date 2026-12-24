// The axis-aligned boxes. The path is ours.
#pragma once
#include "code/core/math/vector.h"

class CAABBox {
public:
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
