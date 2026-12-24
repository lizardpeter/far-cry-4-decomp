// code/core/math/angle.h (partial): an angle in radians.
#pragma once
#include "fc4.h"

FC4_CRT float fmodf(float x, float y);

template <typename F>
class ndAngle {
public:
    F m_value;

    __forceinline ndAngle() {}
    __forceinline explicit ndAngle(F radians) : m_value(radians) {}
    ndAngle(const ndAngle& aIn);
    __forceinline ndAngle& operator=(const ndAngle& a) {
        m_value = a.m_value;
        return *this;
    }

    __forceinline F GetDegrees() const { return m_value * ms_180OnPi; }
    __forceinline void SetDegrees(F degrees) { m_value = degrees * ms_PiOn180; }

    // Into [0, 2 pi).
    void Snap();
    // Into (-pi, pi].
    void SnapPI();
    static ndAngle GetShortestDif(const ndAngle& angleFrom, const ndAngle& angleTo);
    static ndAngle RotateTowards(const ndAngle& angleFrom, const ndAngle& angleTo, F speed);
    // Interpolates the short way round, as long as both are within 2 pi of each other.
    static __forceinline ndAngle Lerp(F lambda, const ndAngle& a, const ndAngle& b) {
        F difference = b.m_value - a.m_value;
        if (difference > PI)
            difference += -TWO_PI;
        else if (difference < -PI)
            difference += TWO_PI;
        return ndAngle(difference * lambda + a.m_value);
    }

    FC4_EXTERN_MEMBER const ndAngle AngleZero;
    static constexpr F ms_180OnPi = F(57.295779513082321);
    static constexpr F ms_PiOn180 = F(0.017453292519943296);  // our name
    static constexpr F PI = F(3.1415926535897932);
    static constexpr F HALF_PI = F(1.5707963267948966);
    static constexpr F TWO_PI = F(6.2831853071795865);
};

__forceinline float ndAbs(float f) { return __builtin_fabsf(f); }

// 180098A60  code/core/math/angle.h:28
template <typename F>
ndAngle<F>::ndAngle(const ndAngle& aIn) : m_value(aIn.m_value) {}

// 18007C930  code/core/math/angle.h:200
template <typename F>
void ndAngle<F>::Snap() {
    if (m_value < 0)
        m_value = fmodf(m_value, TWO_PI) + TWO_PI;
    else if (m_value >= TWO_PI)
        m_value = fmodf(m_value, TWO_PI);
}

// 180639E80  code/core/math/angle.h:215
template <typename F>
void ndAngle<F>::SnapPI() {
    if (m_value > -PI && m_value < PI)
        return;
    Snap();
    if (m_value > PI)
        m_value = -(TWO_PI - m_value);
}

// 1800846F0  code/core/math/angle.h:255
template <typename F>
ndAngle<F> ndAngle<F>::GetShortestDif(const ndAngle& angleFrom, const ndAngle& angleTo) {
    ndAngle from(angleFrom.m_value), to(angleTo.m_value);
    from.Snap();
    to.Snap();
    if (from.m_value > to.m_value) {
        F direct = from.m_value - to.m_value;
        F around = from.m_value - (to.m_value + TWO_PI);
        return ndAngle(ndAbs(direct) < ndAbs(around) ? -direct : -around);
    }
    F direct = to.m_value - from.m_value;
    F around = to.m_value - (from.m_value + TWO_PI);
    return ndAngle(ndAbs(direct) < ndAbs(around) ? direct : around);
}

// 18046D760  code/core/math/angle.h:284
template <typename F>
ndAngle<F> ndAngle<F>::RotateTowards(const ndAngle& angleFrom, const ndAngle& angleTo, F speed) {
    ndAngle difference = GetShortestDif(angleFrom, angleTo);
    if (ndAbs(difference.m_value) <= speed)
        return ndAngle(angleTo.m_value);
    return ndAngle(difference.m_value < 0 ? angleFrom.m_value - speed : angleFrom.m_value + speed);
}
