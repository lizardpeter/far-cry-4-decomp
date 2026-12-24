// CPawnBeautifier: turns what a pawn wants into what its animation shows. Only what is reconstructed.
#pragma once
#include "code/core/math/angle.h"

class CPawnBeautifier {
protected:
    // Degrees a second from one frame's angle to the next one's, smoothed in previousSpeed.
    void ComputeAngularSpeed(float& previousSpeed, ndAngle<float> lastAngleValue, ndAngle<float> desiredAngleValue,
                             float deltaTime);
};
