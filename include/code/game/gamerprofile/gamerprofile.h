// code/game/gamerprofile/gamerprofile.h (partial): a player's settings.
#pragma once
#include "fc4.h"

class CProfileSpecificGameConfig {
public:
    bool IsGamePadActive() const;

    char unk_0[0x74];
    float m_lookSensitivityX;
    float m_lookSensitivityY;
    float m_lookSensitivity;
    float m_mouseAcceleration;
    uint32 m_mouseAccelerationOn;
    uint32 m_mouseInvertY;
    uint32 m_mouseInvertYFlying;
    float m_mouseLookSensitivity;
    uint32 m_lookInvertX;
    uint32 m_lookInvertY;
};
FC4_OFFSET(CProfileSpecificGameConfig, m_mouseLookSensitivity, 0x90);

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

class CGamerProfileManager {
public:
    static CGamerProfileManager* GetInstance();
    CGamerProfile* GetPrimaryGamerProfile() const;
};
