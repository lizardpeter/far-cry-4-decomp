#include "code/game/pawn/beautifiers/pawnbeautifier.h"
#include "framepacing/framerate.h"

extern template ndAngle<float> ndAngle<float>::GetShortestDif(const ndAngle&, const ndAngle&);  // the original's

// P0034. 180B25B90
// The original smooths by a tenth a frame: over a third of a second at 30 fps, and not at all at 1000, where a mouse's
// uneven counts go straight into the animation of turning.
void CPawnBeautifier::ComputeAngularSpeed(float& previousSpeed, ndAngle<float> lastAngleValue,
                                          ndAngle<float> desiredAngleValue, float deltaTime) {
    if (deltaTime <= 0.0f)
        return;
    float target = ndAngle<float>::GetShortestDif(lastAngleValue, desiredAngleValue).m_value * 57.2957764f / deltaTime;
    target = target < -180.0f ? -180.0f : target > 180.0f ? 180.0f : target;
    const float speed = previousSpeed + (target - previousSpeed) * ShareForFrame(0.1, deltaTime);
    // Under 1 degree a second it settles at 0, as the original does.
    previousSpeed = ndAbs(speed) < 0.1f && ndAbs(target) < 1.0f ? 0.0f : speed;
}
