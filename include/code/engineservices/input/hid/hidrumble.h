// HID::CRumble: the rumble of one pad, mixed from four layers (partial).
#pragma once
#include "code/engineservices/input/hid/hidinputdriver.h"

namespace HID {
class CRumble {
public:
    virtual ~CRumble();
    virtual void Reset();
    void Update(float deltaTime, float deviceIdleTime, bool isDeviceConnected);
    void StartRumble(unsigned char layer, const CSmartPtr<IRumbleController>& controller, float duration, float fadeIn,
                     float fadeOut);
    void StopRumble(unsigned char layer, float fadeOut);
    // Expanded in place everywhere.
    __forceinline void PauseRumble() { m_IsPaused = true; }
    __forceinline void ResumeRumble() { m_IsPaused = false; }
    __forceinline float GetLowFrequencyAmplitude() const { return m_IsPaused ? 0.0f : m_LoFrequencyAmplitude; }
    __forceinline float GetHiFrequencyAmplitude() const { return m_IsPaused ? 0.0f : m_HiFrequencyAmplitude; }

private:
    struct RumbleState {
        IRumbleController* m_RumbleController;  // a CSmartPtr
        float m_CurrentTime;
        float m_Duration;
        float m_FadeInDuration;
        float m_FadeOutDuration;
        float m_StopFadeOutDuration;
        float m_PositionInStopFadeOut;
    };

    RumbleState m_Rumble[4];
    float m_LoFrequencyAmplitude;
    float m_HiFrequencyAmplitude;
    float m_DeviceActiveTime;
    bool m_IsPaused;
};
FC4_SIZE(CRumble, 0x98);
}  // namespace HID
