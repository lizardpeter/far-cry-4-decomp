// code/core/math/color.h (partial): colours, kept linear.
#pragma once
#include "code/core/math/vector.h"

extern "C" float powf(float x, float y);  // the original links a thunk

static const float g_powToLinear = 2.2f;

template <class T> class ndColor;

template <> class ndColor<ndVec_tpl<float, 3>> {
public:
    __forceinline void SetFromSRGB(const ndVec_tpl<float, 3>& color) {
        m_linearColor.x = powf(color.x, g_powToLinear);
        m_linearColor.y = powf(color.y, g_powToLinear);
        m_linearColor.z = powf(color.z, g_powToLinear);
    }

    ndVec_tpl<float, 3> m_linearColor;
};

template <> class ndColor<ndVec_tpl<float, 4>> {
public:
    __forceinline void SetFromSRGB(const ndVec_tpl<float, 4>& color) {  // alpha is linear already
        float r = powf(color.x, g_powToLinear);
        float g = powf(color.y, g_powToLinear);
        float b = powf(color.z, g_powToLinear);
        m_linearColor.x = r;
        m_linearColor.y = g;
        m_linearColor.z = b;
        m_linearColor.w = color.w;
    }

    ndVec_tpl<float, 4> m_linearColor;
};
