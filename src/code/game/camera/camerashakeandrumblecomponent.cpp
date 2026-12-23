// code/game/camera/camerashakeandrumblecomponent.cpp (partial): what moves the camera. Missing are the events, the loading of
// the curves, and the pad's rumble and colour.
#include "code/game/camera/camerashakeandrumblecomponent.h"
#include "code/core/math/math.h"

// 18085EC50  code/game/camera/camerashakeandrumblecomponent.cpp:348
void CCameraShakeAndPadRumbleComponent::SQueuedShakeAndRumbleEvents::AdvanceTime(float deltaTime) {
    m_isEventRunning = false;
    for (CCameraShakeAndPadRumbleCurves& effect : m_cameraAndRumbleEffects) {
        effect.m_elapsedTime += deltaTime;
        effect.m_isCurvePlaying = !(effect.m_elapsedTime > effect.m_curveDuration);
        if (effect.m_isCurvePlaying)
            m_isEventRunning = true;
    }
}

__forceinline float CCameraShakeAndPadRumbleComponent::GetCurrentHighestValue(ECameraShakeAndRumble effect) const {
    float highest = 0.0f;
    for (const SQueuedShakeAndRumbleEvents& event : m_eventQueue) {
        if (!event.m_isEventRunning)
            continue;
        const float intensity = event.m_eventIntensityModifierCam;
        const float value = event.m_cameraAndRumbleEffects[effect].GetValue() * intensity;
        if (ndAbs(value) > ndAbs(highest))
            highest = value;
    }
    return highest;
}

// 18086BBA0  code/game/camera/camerashakeandrumblecomponent.cpp:375
void CCameraShakeAndPadRumbleComponent::UpdateCameraMovement() {
    m_cameraOffset = ndAngle3<float>::Angle3Zero;
    m_cameraOffsetPos = ndVec_tpl<float, 3>(0, 0, 0);
    const float roll = GetCurrentHighestValue(ECamera_Roll);
    const float pitch = GetCurrentHighestValue(ECamera_Pitch);
    const float yaw = GetCurrentHighestValue(ECamera_Yaw);
    const float x = GetCurrentHighestValue(ECamera_PosX);
    const float y = GetCurrentHighestValue(ECamera_PosY);
    const float z = GetCurrentHighestValue(ECamera_PosZ);
    const float fullAngle = 0.785398185f;  // a curve's 1 is 45 degrees
    m_cameraOffset[1].m_value += roll * fullAngle;
    m_cameraOffset[0].m_value += pitch * fullAngle;
    m_cameraOffset[2].m_value += yaw * fullAngle;
    m_cameraOffsetPos = ndVec_tpl<float, 3>(x, y, z);
}
