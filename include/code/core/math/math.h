// code/core/math/math.h (partial)
#pragma once
#include "fc4.h"
#include "code/core/math/vector.h"

FC4_CRT float acosf(float x);
FC4_CRT float fmodf(float x, float y);

// Where the line crosses the plane; false (and no point) when they are parallel to within 1e-5.
bool IntersectLineWithPlane(const ndVec_tpl<float, 3>& vLinePoint, const ndVec_tpl<float, 3>& vLineDir,
                            const ndVec_tpl<float, 3>& vPlanePoint, const ndVec_tpl<float, 3>& vPlaneNormal,
                            ndVec_tpl<float, 3>& vIntersectionPoint);
// Moves each component towards vDest at fUnitsPerSecond, without passing it.
void InterpolateVector(ndVec_tpl<float, 2>& vCur, const ndVec_tpl<float, 2>& vDest, float fDeltaTime,
                       float fUnitsPerSecond);
// Closes the share deltaTime * interpSpeed of the distance to the target, at most all of it.
float DeltaInterpolateTo(float actualValue, float targetValue, float deltaTime, float interpSpeed);
// Maps [sourceMin, sourceMax] linearly onto [destMin, destMax], unclamped; destMin when the source range is empty.
float MapValueOntoRange(float sourceValue, float sourceMin, float sourceMax, float destMin, float destMax);

// 1802343C0  code/core/math/math.h:79
inline float NomadSafeAcosf(float val) {
    val = val > -1.0f ? val : -1.0f;
    return acosf(val > 1.0f ? 1.0f : val);
}

// To the nearest multiple of base, halves away from zero.
// 1800E0220  code/core/math/math.h:88
inline float Roundf(float number, float base) {
    number += number > 0.0f ? base * 0.5f : base * -0.5f;
    return number - fmodf(number, base);
}

// What is left after truncation, with f's sign, and +0 for a whole number.
// 180228400  code/core/math/math.h:140
inline float ndFrac(float f) {
    if (__builtin_fabsf(f) >= 2147483648.0f || float(int(f)) == f)
        return 0.0f;
    return f - float(int(f));
}

// 0 to 1 along a sine from its trough at x = -1 to its peak at x = 0, by a ninth-degree Taylor polynomial: away from
// [-1, 0] it soon leaves the sine.
// 180446AB0  code/core/math/math.h:366
inline float NormalCurveInterpol(float x) {
    x = x * 3.1415926535897932f + 1.5707963267948966f;
    float x3 = x * x * x;
    float x5 = x3 * x * x;
    float x7 = x5 * x * x;
    float x9 = x7 * x * x;
    return (x - x3 * (1.0f / 6) + x5 * (1.0f / 120) - x7 * (1.0f / 5040) + x9 * (1.0f / 362880) + 1.0f) * 0.5f;
}
