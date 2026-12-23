// code/core/math/math.cpp
#include "code/core/math/math.h"

// The original is compiled with fast floating point: what it does with NaN is the optimizer's accident, not the
// source's, and isn't reproduced. Every other input gives the same bits.

static inline float Abs(float f) { return __builtin_fabsf(f); }

// 180027780  math.cpp:31
bool IntersectLineWithPlane(const ndVec_tpl<float, 3>& vLinePoint, const ndVec_tpl<float, 3>& vLineDir,
                            const ndVec_tpl<float, 3>& vPlanePoint, const ndVec_tpl<float, 3>& vPlaneNormal,
                            ndVec_tpl<float, 3>& vIntersectionPoint) {
    ndVec_tpl<float, 3> n = vPlaneNormal;
    float invLength = 1.0f / __builtin_sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    n.x *= invLength;
    n.y *= invLength;
    n.z *= invLength;

    const ndVec_tpl<float, 3> dir = vLineDir;
    float cosine = dir.x * n.x + dir.y * n.y + dir.z * n.z;
    if (!(Abs(cosine) > 0.00001f))
        return false;

    const ndVec_tpl<float, 3> from = vLinePoint;
    float d = -(vPlanePoint.x * n.x + vPlanePoint.y * n.y + vPlanePoint.z * n.z);
    float t = (d + (from.x * n.x + from.y * n.y + from.z * n.z)) * (-1.0f / cosine);
    vIntersectionPoint.y = from.y + dir.y * t;
    vIntersectionPoint.x = from.x + dir.x * t;
    vIntersectionPoint.z = from.z + dir.z * t;
    return true;
}

static inline void StepTowards(float& cur, const float& dest, float step) {
    if (cur > dest) {
        cur -= step;
        if (cur < dest)
            cur = dest;
    } else if (cur < dest) {
        cur += step;
        if (cur > dest)
            cur = dest;
    }
}

// 180025590  math.cpp:96
void InterpolateVector(ndVec_tpl<float, 2>& vCur, const ndVec_tpl<float, 2>& vDest, float fDeltaTime,
                       float fUnitsPerSecond) {
    float step = fDeltaTime * fUnitsPerSecond;
    StepTowards(vCur.x, vDest.x, step);
    StepTowards(vCur.y, vDest.y, step);
}

// 18001D1D0  math.cpp:114
float DeltaInterpolateTo(float actualValue, float targetValue, float deltaTime, float interpSpeed) {
    if (deltaTime == 0.0f)
        return actualValue;

    float distance = targetValue - actualValue;
    if (Abs(distance) < 0.001)
        return targetValue;

    float delta = distance * interpSpeed * deltaTime;
    if (delta * delta > distance * distance)
        delta = distance;
    if (Abs(delta) > 0.001)
        return actualValue + delta;
    return targetValue;
}

// 18001E870  math.cpp:150
float MapValueOntoRange(float sourceValue, float sourceMin, float sourceMax, float destMin, float destMax) {
    float ratio = sourceMax - sourceMin;
    if (ratio != 0.0f)
        ratio = (sourceValue - sourceMin) / ratio;
    return (destMax - destMin) * ratio + destMin;
}
