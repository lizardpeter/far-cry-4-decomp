// CAnimationComponent: an entity's animated skeleton. Only what is used.
#pragma once
#include "code/core/math/vector.h"

class CAnimationComponent {
private:
    void UpdateRagdollDriver(float deltaTime);

    unsigned char unk_000[0x328];
    ndVec_tpl<float, 3> m_animationVelocity;  // the animation's own movement, smoothed; a ragdoll starts with it. Our name

    static __forceinline void CheckLayout() { FC4_OFFSET(CAnimationComponent, m_animationVelocity, 0x328); }
};
