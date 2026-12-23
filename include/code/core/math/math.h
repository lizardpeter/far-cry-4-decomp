// code/core/math/math.h (partial)
#pragma once
#include "code/core/math/vector.h"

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
