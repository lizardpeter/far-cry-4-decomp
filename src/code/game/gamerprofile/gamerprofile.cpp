// code/game/gamerprofile/gamerprofile.cpp (partial): the look sensitivities, as the options menu's 0 to 100.
#include "fc4.h"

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

class CProfileSpecificGameConfig {
public:
    char unk_0[0x7C];
    float m_lookSensitivity;
    float m_mouseAcceleration;
    uint32 m_mouseAccelerationOn;
    uint32 m_mouseInvertY;
    uint32 m_mouseInvertYFlying;
    float m_mouseLookSensitivity;
};

class CGamerProfile {
public:
    uint32 GetLookSensitivityScale() const;
    void SetLookSensitivityScale(uint32 scale);
    uint32 GetMouseLookSensitivityScale() const;
    void SetMouseLookSensitivityScale(uint32 scale);
    uint32 GetMouseAcceleration() const;
    void SetMouseAcceleration(uint32 scale);

private:
    // Both ours: inlined everywhere. Rounds down, so a scale may read back one less than was set.
    static __forceinline uint32 ToScale(float value, float minimum, float maximum) {
        uint32 scale = static_cast<uint32>((value - minimum) / (maximum - minimum) * 100.0f);
        return scale <= 100 ? scale : 100;
    }
    static __forceinline float FromScale(uint32 scale, float minimum, float maximum) {
        float share = static_cast<float>(scale) * 0.01f;
        share = share <= 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
        return (maximum - minimum) * share + minimum;
    }

public:
    char unk_0[0xB8];
    CProfileSpecificGameConfig* m_profileSpecificGameConfig;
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
