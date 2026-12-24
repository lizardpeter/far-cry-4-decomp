#include "code/game/camera/camerapawncomponent.h"
#include "code/game/camera/camerashakeandrumblecomponent.h"
#include "fov/fov.h"
#include "latch/late_latch.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateCurrentFOV,
             "?UpdateCurrentFOV@CCameraPawnComponent@@AEAAXAEAVCPawnFOV@@00MAEAMMPEAVCPawn@@@Z", CCameraPawnComponent* self,
             CPawnFOV& baseFov, CPawnFOV& zoomFov, CPawnFOV& zoomX2Fov, float typicalFovValue, float& currentFovValue,
             float deltaTime, CPawn* pawn);

static __forceinline float Blend(const CPawnFOV& fov, float from, float to) {
    return (to - from) * fov.m_fovOverrideMagnitude + from;
}

// P0080 (B0030). 180861DC0
// Besides the game's field of view, which stays what it was because the game's code reads it and blends from it, computes
// the one to show, for CCameraComponent::Update. The noise moves once a frame, and weapon and world get the same.
void CCameraPawnComponent::UpdateCurrentFOV(CPawnFOV& baseFov, CPawnFOV& zoomFov, CPawnFOV& zoomX2Fov,
                                            float typicalFovValue, float& currentFovValue, float deltaTime,
                                            CPawn* pawn) {
    SPlayerView& view = g_playerView;
    const auto* shake = pawn->GetEntity().GetPtr()->GetComponent<CCinemaCameraShakeAndPadRumbleComponent, 2>();
    const float shakeOffset = shake ? shake->m_fovOffset : 0.0f;

    if (&currentFovValue == &m_currentNearFOV) {
        currentFovValue = zoomX2Fov.Apply(zoomFov.Apply(baseFov.Apply(typicalFovValue))) + shakeOffset + m_noiseCurrent;
        view.m_nearFov = currentFovValue;
        view.m_shownNearFov = WidenNearFOV(currentFovValue, view.m_fov, view.m_shownFov);
        return;
    }

    OriginalUpdateCurrentFOV(this, baseFov, zoomFov, zoomX2Fov, typicalFovValue, currentFovValue, deltaTime, pawn);

    if (view.m_camera != this) {
        view = SPlayerView();
        view.m_camera = this;
    }
    if (baseFov.m_fovOverrideMagnitude == 0.0f) {
        view.m_blendFrom = 0.0f;
    } else if (baseFov.m_fovOverride != view.m_blendFrom && baseFov.m_fovOverride == view.m_fov) {
        view.m_blendFrom = view.m_fov;
        view.m_blendFromShown = view.m_shownFov;
    }
    if (zoomFov.m_fovOverrideEnabled) {
        view.m_binoculars = pawn->AreBinocularsEquipped();
        // Blends that aren't for aiming go from the base to the zoom.
        view.m_aiming = view.m_binoculars || pawn->GetSkills().m_useIronSight || !baseFov.m_fovOverrideEnabled;
    }
    const float base =
        baseFov.m_fovOverride == view.m_blendFrom ? view.m_blendFromShown : WidenFOV(baseFov.m_fovOverride);
    const float zoom = view.m_aiming ? WidenZoomFOV(zoomFov.m_fovOverride, view.m_binoculars)
                                     : WidenFOV(zoomFov.m_fovOverride);
    float shown = Blend(baseFov, WidenFOV(typicalFovValue), base);
    shown = Blend(zoomFov, shown, zoom);
    shown = Blend(zoomX2Fov, shown, WidenZoomFOV(zoomX2Fov.m_fovOverride, false));

    view.m_fov = view.m_nearFov = currentFovValue;
    view.m_shownFov = view.m_shownNearFov = shown + shakeOffset + m_noiseCurrent;
}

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

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CCameraPawnComponent@@UEAAXMW4EEntityUpdateFlags@@@Z",
             CCameraPawnComponent* self, float deltaTime, EEntityUpdateFlags updateFlags);

extern template Gear::Quaternion4<float> ndAngle3<float>::ToQuaternion() const;  // the game's

// P0050 (B0115). 180871E30
// Tells the late latch when this camera shows nothing but the pawn's view. The original's work is left alone.
void CCameraPawnComponent::Update(float deltaTime, EEntityUpdateFlags updateFlags) {
    const bool isBlending = m_blendTime > 0.0f;
    OriginalUpdate(this, deltaTime, updateFlags);
    if (!m_isUpdated || !m_active || isBlending || m_useLockedPosition || IsLookingAt())
        return;
    CPawn* pawn = GetAttachedPawn();
    if (!pawn || !pawn->GetEntity().GetPtr() || !pawn->GetEntity().GetPtr()->IsOkToUpdate() || !pawn->IsFirstPerson())
        return;
    // The bone's x axis: the camera's, with the offsets for sway, recoil and shakes taken off again.
    const CSceneCamera& camera = ReadSceneCamera();
    const Matrix44_tpl<float> offset(m_cameraOffset.ToQuaternion());
    const ndVec_tpl<float, 3> right = Cross(camera.m_frontVector, camera.m_upVector);
    LateLatchNote(camera, right * offset.m[0].x + camera.m_frontVector * offset.m[1].x + camera.m_upVector * offset.m[2].x,
                  *pawn);
}
