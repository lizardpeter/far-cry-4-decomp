// code/game/gamerprofile/gamerprofile.cpp (partial): the look sensitivities, as the options menu's 0 to 100.
#include "code/game/gamerprofile/gamerprofile.h"

class CInputController {
private:
    FC4_EXTERN_MEMBER float ms_LookSensitivityMin;       // 0.2
    FC4_EXTERN_MEMBER float ms_LookSensitivityMax;       // 4
    FC4_EXTERN_MEMBER float ms_MouseLookSensitivityMin;  // 0.2
    FC4_EXTERN_MEMBER float ms_MouseLookSensitivityMax;  // 4
    FC4_EXTERN_MEMBER float ms_MouseAccelerationMin;     // 1
    FC4_EXTERN_MEMBER float ms_MouseAccelerationMax;     // 1.6
    friend class CGamerProfile;
};

// 180AA6860  gamerprofile.cpp:489
uint32 CGamerProfile::GetLookSensitivityScale() const {
    return ToScale(m_profileSpecificGameConfig->m_lookSensitivity, CInputController::ms_LookSensitivityMin,
                   CInputController::ms_LookSensitivityMax);
}

// 180AA68B0
void CGamerProfile::SetLookSensitivityScale(uint32 scale) {
    m_profileSpecificGameConfig->m_lookSensitivity =
        FromScale(scale, CInputController::ms_LookSensitivityMin, CInputController::ms_LookSensitivityMax);
}

// 180AA6910
uint32 CGamerProfile::GetMouseLookSensitivityScale() const {
    return ToScale(m_profileSpecificGameConfig->m_mouseLookSensitivity, CInputController::ms_MouseLookSensitivityMin,
                   CInputController::ms_MouseLookSensitivityMax);
}

// 180AA6960
void CGamerProfile::SetMouseLookSensitivityScale(uint32 scale) {
    m_profileSpecificGameConfig->m_mouseLookSensitivity =
        FromScale(scale, CInputController::ms_MouseLookSensitivityMin, CInputController::ms_MouseLookSensitivityMax);
}

// 180AA69C0
uint32 CGamerProfile::GetMouseAcceleration() const {
    return ToScale(m_profileSpecificGameConfig->m_mouseAcceleration, CInputController::ms_MouseAccelerationMin,
                   CInputController::ms_MouseAccelerationMax);
}

// 180AA6A10
void CGamerProfile::SetMouseAcceleration(uint32 scale) {
    m_profileSpecificGameConfig->m_mouseAcceleration =
        FromScale(scale, CInputController::ms_MouseAccelerationMin, CInputController::ms_MouseAccelerationMax);
}
