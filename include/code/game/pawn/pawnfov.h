// code/game/pawn/pawnfov.h (partial): one of the fields of view that zooming and scripts blend in, radians.
#pragma once
#include "fc4.h"

class CPawnFOV {
public:
    __forceinline float Apply(float fov) const { return (m_fovOverride - fov) * m_fovOverrideMagnitude + fov; }  // our name

    void* vtable;
    bool m_aimHelperActivated;
    bool m_fovOverrideEnabled;
    float m_fovOverrideTransitionTime;
    float m_fovOverrideTransitionPercent;
    float m_fovOverrideMagnitude;  // 0 to 1: the percentage through the transition curve
    float m_fovOverride;
    void* m_fovOverrideTransitionCurve[2];
};
FC4_SIZE(CPawnFOV, 0x30);
