#include "code/game/camera/camerapawncomponent.h"
#include "latch/late_latch.h"
#include "runtime/enhanced.h"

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
