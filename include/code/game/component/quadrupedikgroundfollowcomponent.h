// code/game/component/quadrupedikgroundfollowcomponent.h (partial): how an animal stands on uneven ground.
#pragma once
#include "code/core/math/vector.h"

namespace IKGroundFollowMaths {
template <class T>
void SmoothValue(T& src, T dst, float factor, float dt, bool reset);
}
