#include "code/engine/entity/component/cameracomponent.h"
#include "code/game/camera/camerathirdvehiclecomponent.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "fov/fov.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CCameraComponent@@UEAAXMW4EEntityUpdateFlags@@@Z", CCameraComponent* self,
             float deltaTime, EEntityUpdateFlags updateFlags);

// What an override made of a camera's field of view, and what it was before.
static struct SOverridden {
    const CCameraComponent* m_camera;
    float m_wroteFov, m_wroteNearFov;
    float m_fov, m_nearFov;
} g_overridden[4];
static unsigned int g_nextOverridden;

// P0080 (B0031, B0032). 18067B500
// Puts the player's field of view in the scene camera of the first-person view and of the one behind a vehicle. All
// others, and overrides, keep the one they were made with. CRenderConfig's scale has no effect.
// The original works in place, so a camera that doesn't set its field of view each frame has the scale and the override
// applied again and again, and keeps the override's afterwards.
void CCameraComponent::Update(float deltaTime, EEntityUpdateFlags updateFlags) {
    CSceneCamera& picture = m_cameraHandle.ModifyOriginal();
    float fov = picture.m_currentFOV.x, nearFov = picture.m_currentNearFOV.x;
    const float typical = picture.m_typicalFOV.x;
    float shownTypical = typical;

    SOverridden* overridden = nullptr;
    for (SOverridden& o : g_overridden)
        if (o.m_camera == this)
            overridden = &o;

    SPlayerView& view = g_playerView;
    if (m_active)
        view.m_inUse = view.m_camera == this;
    const float widestHip = GetPlayerFOV() > kGameFOV ? GetPlayerFOV() : kGameFOV;
    if (view.m_camera == this && fov == view.m_fov) {
        nearFov = nearFov == view.m_nearFov ? view.m_shownNearFov : view.m_shownFov;
        fov = view.m_shownFov;
        // The level of detail goes by current over typical and the shadows reach as far as the typical one: neither may
        // see the wide view as a zoom out.
        shownTypical = typical > widestHip ? typical : widestHip;
    } else if (GetHierarchyInfo() == CCameraThirdVehicleComponent::GetClassHierarchyInfo()) {
        fov = WidenFOV(fov);
        nearFov = WidenFOV(nearFov);
        shownTypical = typical > widestHip ? typical : widestHip;
    } else if (overridden && fov == overridden->m_wroteFov && nearFov == overridden->m_wroteNearFov) {
        fov = overridden->m_fov;
        nearFov = overridden->m_nearFov;
    }

    const float scale = CRenderConfig::GetInstance()->m_fovScaleFactor;
    const float unscale = scale > 0.0f ? 1.0f / scale : 1.0f;
    picture.SetFOV(fov * unscale, CSimpleCamera::EFOV_Current);
    picture.SetFOV(nearFov * unscale, CSimpleCamera::EFOV_Near);
    OriginalUpdate(this, deltaTime, updateFlags);

    if (shownTypical != typical)
        picture.SetFOV(shownTypical + (typical - shownTypical) * (m_fovOverrideDelta / m_fovOverrideBlendTime),
                       CSimpleCamera::EFOV_Typical);
    picture.SetFOV(LimitFOV(picture.m_currentFOV.x), CSimpleCamera::EFOV_Current);
    picture.SetFOV(LimitFOV(picture.m_currentNearFOV.x), CSimpleCamera::EFOV_Near);

    if (m_fovOverrideDelta > 0.0f) {
        if (!overridden)
            overridden = &g_overridden[g_nextOverridden++ % 4];
        *overridden = {this, picture.m_currentFOV.x, picture.m_currentNearFOV.x, fov, nearFov};
    } else if (overridden) {
        overridden->m_camera = nullptr;
    }
}
