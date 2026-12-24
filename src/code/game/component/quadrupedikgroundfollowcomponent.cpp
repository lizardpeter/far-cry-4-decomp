// code/game/component/quadrupedikgroundfollowcomponent.cpp (partial)
#include "code/game/component/quadrupedikgroundfollowcomponent.h"

// 1808AAAD0  code/game/component/quadrupedikgroundfollowcomponent.cpp:134  BeautifierMaths::DampIIR once more
template <class T>
void IKGroundFollowMaths::SmoothValue(T& src, T dst, float factor, float dt, bool reset) {
    if (reset || factor + dt == 0.0f)
        src = dst;
    else
        src = (src * factor + dst * dt) * (1.0f / (factor + dt));
}
template void IKGroundFollowMaths::SmoothValue(ndVec_tpl<float, 3>& src, ndVec_tpl<float, 3> dst, float factor, float dt,
                                               bool reset);
