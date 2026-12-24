#include "code/game/component/quadrupedikgroundfollowcomponent.h"

FC4_CRT double exp(double x);

// P0033. 1808AAAD0  As BeautifierMaths::DampIIR.
template <>
void IKGroundFollowMaths::SmoothValue(ndVec_tpl<float, 3>& src, ndVec_tpl<float, 3> dst, float factor, float dt, bool reset) {
    if (reset || factor <= 0.0f)
        src = dst;
    else
        src = dst + (src - dst) * (float)exp(-(double)dt / factor);
}
