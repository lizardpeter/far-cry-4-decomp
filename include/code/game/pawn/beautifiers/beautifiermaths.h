// code/game/pawn/beautifiers/beautifiermaths.h (partial): smoothing for what is laid over a pawn's pose.
#pragma once
#include "code/core/math/angle3.h"
#include "code/core/math/vector.h"

namespace BeautifierMaths {

// beautifiermaths.h:119. Nearer to dst by dt / (factor + dt) of the way: 1 - exp(-dt / factor) for short frames only.
template <class T>
T DampIIR(T src, T dst, float factor, float dt) {
    const float total = factor + dt;
    if (total == 0.0f)
        return dst;
    return (src * factor + dst * dt) * (1.0f / total);
}

}  // namespace BeautifierMaths
