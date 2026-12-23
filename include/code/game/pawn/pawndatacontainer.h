// code/game/pawn/pawndatacontainer.h (partial). A pawn has two: what input and AI want, and what it came to.
#pragma once
#include "code/core/math/angle3.h"

class CPawnDataContainer {
public:
    void SetCameraOffset(const ndAngle3<float>& offset, bool forceOffset);

    char unk_00[0x80];
    ndAngle3<float> m_cameraOffset;
    ndAngle3<float> m_lookAngles;
    ndAngle3<float> m_aimAngles;
    float m_lookDistance;
    float m_aimDistance;
    ndVec_tpl<float, 3> m_cameraPositionOffset;
    ndVec_tpl<float, 3> m_shootAtPos;
    ndAngle3<float> m_cameraShakeOffset;
    ndVec_tpl<float, 3> m_cameraShakePositionOffset;
    ndAngle<float> m_cameraRecoilOffset;
    ndAngle3<float> m_cameraMarksmanSwayOffset;
    ndAngle3<float> m_cameraBeautifierOffset;
    ndVec_tpl<float, 3> m_cameraBeautifierPosOffset;
    ndAngle3<float> m_targetCameraBeautifierOffset;
};
FC4_OFFSET(CPawnDataContainer, m_cameraPositionOffset, 0xAC);
FC4_OFFSET(CPawnDataContainer, m_targetCameraBeautifierOffset, 0x104);
