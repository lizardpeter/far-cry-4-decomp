// code/game/pawn/pawndatacontainer.h (partial). A pawn has two: what input and AI want, and what it came to.
#pragma once
#include "code/core/math/angle3.h"

class CPawnDataContainer {
public:
    void SetCameraOffset(const ndAngle3<float>& offset, bool forceOffset);
    void SetLookStickValues(float x, float y);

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
    char unk_110[0x128 - 0x110];
    int m_stance;  // EStanceCrouch is 1
    char unk_12C[0x148 - 0x12C];
    ndVec_tpl<float, 3> m_worldSpeed;
    char unk_154[0x1B0 - 0x154];
    ndAngle3<float> m_ironsightOffset;  // our name
    char unk_1BC[0x1D4 - 0x1BC];
    float m_lookStickValues[2];
};
FC4_OFFSET(CPawnDataContainer, m_lookStickValues, 0x1D4);
FC4_OFFSET(CPawnDataContainer, m_cameraPositionOffset, 0xAC);
FC4_OFFSET(CPawnDataContainer, m_targetCameraBeautifierOffset, 0x104);
