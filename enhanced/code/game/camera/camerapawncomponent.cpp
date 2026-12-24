#include "code/game/camera/camerapawncomponent.h"

FC4_CRT double exp(double x);

// P0033 (B0029). 18086B6E0  As BeautifierMaths::DampIIR, with a factor of 0.3 s.
void CCameraPawnComponent::UpdateCameraOffsetModifiers(float deltaTime, CPawn* pawn) {
    if (!pawn->GetSkills().m_doBlendCameraBeautifierOffset)
        return;
    CPawnDataContainer& desired = pawn->GetDesiredData();
    CPawnDataContainer& effective = pawn->GetWritableEffectiveData();
    const ndAngle3<float> target = desired.m_targetCameraBeautifierOffset;
    ndAngle3<float> rest = (desired.m_cameraBeautifierOffset - target) * (float)exp(-(double)deltaTime / 0.3);
    if (rest.IsZero()) {
        pawn->GetSkills().m_doBlendCameraBeautifierOffset = false;
        rest = ndAngle3<float>::Angle3Zero;
    }
    const ndAngle3<float> offset = target + rest;
    desired.m_cameraBeautifierOffset = offset;
    effective.m_cameraBeautifierOffset = offset;
}
