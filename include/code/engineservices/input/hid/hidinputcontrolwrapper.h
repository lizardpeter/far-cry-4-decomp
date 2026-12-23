// HID::ControlWrapper: a named control and what was asked of it this frame.
#pragma once
#include "code/engineservices/input/hid/hidinputmappercontrols.h"

namespace HID {
// Each answer is kept until the next InputMapper::Update, however often it is asked for.
class ControlWrapper {
public:
    __forceinline float GetControlIdleTime() {
        if (m_IdleTimeDirty) {
            m_IdleTime = m_Control ? m_Control->GetControlIdleTime() : -1.0f;
            m_IdleTimeDirty = false;
        }
        return m_IdleTime;
    }
    __forceinline float GetControlValue() {
        if (m_ControlValueDirty) {
            m_ControlValue = m_Control ? m_Control->GetControlValue() : 0.0f;
            m_ControlValueDirty = false;
        }
        return m_ControlValue;
    }
    __forceinline bool IsControlDown() {
        if (m_IsControlDownDirty) {
            m_IsControlDown = m_Control && m_Control->IsControlDown();
            m_IsControlDownDirty = false;
        }
        return m_IsControlDown;
    }
    __forceinline bool IsControlPressed() {
        if (m_IsControlPressedDirty) {
            m_IsControlPressed = m_Control && m_Control->IsControlPressed();
            if (m_IsControlPressed)
                m_ControlTimeSinceLastPressed = 0.0;
            m_IsControlPressedDirty = false;
        }
        return m_IsControlPressed;
    }
    __forceinline bool IsControlReleased() {
        if (m_IsControlReleasedDirty) {
            m_IsControlReleased = m_Control && m_Control->IsControlReleased();
            m_IsControlReleasedDirty = false;
        }
        return m_IsControlReleased;
    }
    __forceinline bool IsSignalTriggered() const { return m_Control && m_Control->IsSignalTriggered(); }
    __forceinline double GetControlTimeSinceLastPressed() const { return m_ControlTimeSinceLastPressed; }
    __forceinline Controls::AbstractInput* GetControl() const { return m_Control; }

    // Private in the original.
    uint64 m_DefinitionTAG;
    char* m_Name;
    Controls::AbstractInput* m_Control;
    uint32 m_ID;
    double m_ControlTimeSinceLastPressed;
    float m_IdleTime;
    float m_ControlValue;
    bool m_IsControlDown;
    bool m_IsControlPressed;
    bool m_IsControlReleased;
    bool m_AlreadyUpdatedThisFrame;
    bool m_IdleTimeDirty;
    bool m_ControlValueDirty;
    bool m_IsControlDownDirty;
    bool m_IsControlPressedDirty;
    bool m_IsControlReleasedDirty;
    bool m_needsUpdate;
};
FC4_SIZE(ControlWrapper, 0x40);
}  // namespace HID
