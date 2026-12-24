// code/game/camera/camerathirdcomponent.cpp (partial)
#include "code/game/camera/camerathirdcomponent.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"

namespace {
constexpr uint32 Signal_zoom_camera_third = 0x0BB091AE;
constexpr uint32 Signal_look = 0x2B3AD402;
constexpr uint32 Signal_killcam_look = 0x0FF29F13;
constexpr uint32 Signal_ToggleFreeLook = 0x9FD71256;  // our names: the shipped input map doesn't send these
constexpr uint32 Signal_FreeLookOn = 0x3DC52EEC;
constexpr uint32 Signal_FreeLookOff = 0xF01041DC;
constexpr float RAD_TO_DEG = 57.29578f;  // one step above the other files'
}  // namespace

// 180872D50  camerathirdcomponent.cpp:57
void CCameraThirdInputListener::Execute(const CActionValue& actionValue, SContext&) {
    const CInputAxisValue& axis = actionValue.m_axisValue;
    if (actionValue.m_signal == Signal_zoom_camera_third) {
        float distance = m_camera->m_distance;
        m_camera->m_distance = distance * axis.GetAxisValue(0) * 0.05f + distance;
        if (m_camera->m_distance < 0.1f)
            m_camera->m_distance = 0.1f;
    }
    if (actionValue.m_signal == Signal_look || actionValue.m_signal == Signal_killcam_look) {
        CTimer::GetInstance()->GetFrameGameTime();
        m_camera->m_yawSpeed = axis.GetAxisValue(0) * RAD_TO_DEG;
        m_camera->m_pitchSpeed = axis.GetAxisValue(1) * RAD_TO_DEG;
        m_camera->m_lookReceived = true;
    }
    if (actionValue.m_signal == Signal_ToggleFreeLook) {
        m_camera->m_freeLook = !m_camera->m_freeLook;
        m_camera->m_freeLookChanged = true;
    }
    if (actionValue.m_signal == Signal_FreeLookOn) {
        m_camera->m_freeLook = true;
        m_camera->m_freeLookChanged = true;
    }
    if (actionValue.m_signal == Signal_FreeLookOff) {
        m_camera->m_freeLook = false;
        m_camera->m_freeLookChanged = true;
    }
}
