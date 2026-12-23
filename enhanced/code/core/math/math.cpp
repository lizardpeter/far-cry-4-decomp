#include "code/core/math/math.h"
#include "runtime/enhanced.h"

FC4_CRT double exp(double x);

// P0001 (B0002). 18001D1D0
// The original closes interpSpeed * deltaTime of the distance per call, so where it ends depends on how many frames
// there were, and it jumps to the target as soon as one step is under 0.001: at 1000 fps and a speed of 5 that is from
// 0.2 away. This is the limit it tends to with short frames, at every frame rate.
float DeltaInterpolateTo(float actualValue, float targetValue, float deltaTime, float interpSpeed) {
    if (deltaTime == 0.0f)
        return actualValue;
    float distance = targetValue - actualValue;
    if (distance < 0.001f && distance > -0.001f)
        return targetValue;
    return (float)(targetValue - distance * exp(-(double)interpSpeed * deltaTime));
}
