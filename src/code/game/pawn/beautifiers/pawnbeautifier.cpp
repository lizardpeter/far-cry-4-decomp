// code/game/pawn/beautifiers/pawnbeautifier.cpp (partial)
#include "code/game/pawn/beautifiers/pawnbeautifier.h"

// 180B25B90  code/game/pawn/beautifiers/pawnbeautifier.cpp:676
void CPawnBeautifier::ComputeAngularSpeed(float& previousSpeed, ndAngle<float> lastAngleValue,
                                          ndAngle<float> desiredAngleValue, float deltaTime) {
    float speed = ndAngle<float>::GetShortestDif(lastAngleValue, desiredAngleValue).m_value * 57.2957764f / deltaTime;
    speed = speed > -180.0f ? speed : -180.0f;
    speed = speed > 180.0f ? 180.0f : speed;
    speed = (speed - previousSpeed) * 0.1f + previousSpeed;
    previousSpeed = ndAbs(speed) >= 0.1f ? speed : 0.0f;
}
