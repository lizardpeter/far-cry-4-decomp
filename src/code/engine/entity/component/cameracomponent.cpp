// code/engine/entity/component/cameracomponent.cpp (without the constructor, destructor, Init and the registration of
// properties and events)
#include "code/engine/entity/component/cameracomponent.h"
#include "code/core/math/matrix.h"
#include "code/engineservices/timer/timer.h"
#include "code/graphicsrenderer/helpers/camerahelper.h"
#include "code/graphicstoolbox/config/renderconfig.h"

FC4_CRT float powf(float x, float y);
FC4_CRT float acosf(float x);

static const float kMinFOVBlendTime = 0.000001f;

// 0 to 1 for 0 to 1: linear, or a smooth step to the given power.
static __forceinline float SmoothStep(float x, uint32 power) {
    if (power == 0)
        return x;
    x = (3.0f - x * 2.0f) * (x * x);
    x = x > 0.0f ? x : 0.0f;
    x = x > 1.0f ? 1.0f : x;
    return powf(x, float(power));
}

// The rotation t of the way from `from` to `to`, the short way; `to` when they are the same.
static __forceinline Gear::Quaternion4<float> Slerp(const Gear::Quaternion4<float>& from,
                                                    const Gear::Quaternion4<float>& to, float t) {
    float cosine = (from.x * to.x + from.z * to.z) + (from.y * to.y + from.w * to.w);
    if (!(cosine > -1.0f) || cosine >= 1.0f)
        return to;
    float angle, weightFrom, weightTo;
    if (cosine < 0.0f) {
        angle = acosf(-cosine);
        weightFrom = sinf((1.0f - t) * angle);
        weightTo = -sinf(angle * t);
    } else {
        angle = acosf(cosine);
        weightFrom = sinf((1.0f - t) * angle);
        weightTo = sinf(angle * t);
    }
    if (!(ndAbs(angle) > 0.000001f))
        return to;
    float scale = 1.0f / sinf(angle);
    weightFrom *= scale;
    weightTo *= scale;
    Gear::Quaternion4<float> q(weightFrom * from.x + weightTo * to.x, weightFrom * from.y + weightTo * to.y,
                               weightFrom * from.z + weightTo * to.z, weightFrom * from.w + weightTo * to.w);
    q.Normalize();
    return q;
}

// 180672B60  cameracomponent.cpp:89
void CCameraComponent::UnloadAsynchData() {
    if (CTerminalManager* terminals = CTerminalManager::GetInstance())
        terminals->OnCameraUnloaded(this);
}

// 180673110  cameracomponent.cpp:113
void CCameraComponent::EnableFOVOverride(bool enable, float blendTime) {
    m_enableFovOverride = enable;
    m_fovOverrideBlendTime = blendTime < kMinFOVBlendTime ? kMinFOVBlendTime : blendTime;
}

// 180673140  cameracomponent.cpp:120
void CCameraComponent::EnableFOVOverrideWithMomentum(bool enable, float blendTime) {
    float oldBlendTime = m_fovOverrideBlendTime;
    m_enableFovOverride = enable;
    m_fovOverrideBlendTime = blendTime < kMinFOVBlendTime ? kMinFOVBlendTime : blendTime;
    if (enable)
        m_fovOverrideDelta = m_fovOverrideDelta / oldBlendTime * m_fovOverrideBlendTime;
    else
        m_fovOverrideDelta = m_fovOverrideBlendTime;
}

// 180672B80  cameracomponent.cpp:137
void CCameraComponent::SetFOVOverride(float FOV, float nearFOV) {
    m_fovOverride = FOV;
    m_nearFovOverride = nearFOV;
}

// 18067B500  cameracomponent.cpp:144
void CCameraComponent::Update(float deltaTime, EEntityUpdateFlags) {
    CSceneCamera& sceneCamera = m_cameraHandle.ModifyOriginal();

    if (m_enableFovOverride)
        m_fovOverrideDelta += deltaTime;
    else
        m_fovOverrideDelta -= deltaTime;
    m_fovOverrideDelta = m_fovOverrideDelta > 0.0f ? m_fovOverrideDelta : 0.0f;
    m_fovOverrideDelta = m_fovOverrideBlendTime >= m_fovOverrideDelta ? m_fovOverrideDelta : m_fovOverrideBlendTime;
    float blend = SmoothStep(m_fovOverrideDelta / m_fovOverrideBlendTime, m_smoothStepFactor);

    // The scale multiplies what the scene camera holds, so whoever derives from this must have set it since the last
    // update.
    float scale = CRenderConfig::GetInstance()->m_fovScaleFactor;
    float fov = scale * sceneCamera.m_currentFOV.x;
    float nearFov = scale * sceneCamera.m_currentNearFOV.x;
    fov += (m_fovOverride - fov) * blend;
    nearFov += (m_nearFovOverride - nearFov) * blend;
    sceneCamera.m_currentFOV.x = sceneCamera.m_currentFOV.y = fov;
    sceneCamera.m_currentNearFOV.x = sceneCamera.m_currentNearFOV.y = nearFov;
    sceneCamera.m_typicalFOV.y = sceneCamera.m_typicalFOV.x;
    sceneCamera.m_nearDistance = m_nearDistance;
    sceneCamera.m_farDistance = m_farDistance;
    CCameraHelper::ComputeUnderWater(sceneCamera, CTimer::GetInstance()->GetFrameGameTime());
}

// 180681C00  cameracomponent.cpp:197
void CCameraComponent::BlendWithPreviousCamera(ndVec_tpl<float, 3>* pos, ndAngle3<float>* angles, float deltaTime) {
    if (!(m_blendTime > 0.0f))
        return;
    float blend = SmoothStep(1.0f - m_blendTime / m_currentTotalBlendTime, m_smoothStepFactor);
    if (m_previousCamera.GetPtr()) {
        if (pos)
            *pos = m_previousCameraPos + (*pos - m_previousCameraPos) * blend;
        if (angles)
            angles->SetFromMatrix(
                Matrix44_tpl<float>(Slerp(m_previousCameraRot, angles->ToQuaternion(), blend)));
    }
    m_blendTime -= deltaTime;
}

// 180675D50  cameracomponent.cpp:233
bool CCameraComponent::OnSwitchToEvent(const CBaseEvent&) {
    for (unsigned int i = 0; i < CTerminalManager::GetInstance()->GetTerminalCount(); ++i)
        if (CTerminal* terminal = CTerminalManager::GetInstance()->GetTerminal(i))
            terminal->SetCamera(m_entity, false);
    return true;
}

// 180675DC0  cameracomponent.cpp:250
void CCameraComponent::Activate(ITerminal* terminal) {
    m_terminal = terminal;
    m_active = true;
    m_blendTime = m_currentTotalBlendTime;
    UpdateSceneCamera();
}

// 180FD7000  cameracomponent.h:39
void CCameraComponent::DeActivate() { m_active = false; }

// 180672B90  cameracomponent.cpp:261
void CCameraComponent::CancelBlend() { m_blendTime = 0.0f; }

// 180672BA0  cameracomponent.cpp:271
void CCameraComponent::ReSetBlendTime() { m_currentTotalBlendTime = m_totalBlendTime; }

// 180673190  cameracomponent.cpp:277
void CCameraComponent::SetFocus(TEntityHandle<CEntity> entity) { m_focusEntityID = entity.GetId(); }

// 180672BB0  cameracomponent.cpp:289
float CCameraComponent::GetFOVInDeg() const { return m_fov * 57.2957795130823209f; }

// 180672BC0  cameracomponent.cpp:295
void CCameraComponent::SetFOVInDeg(float fov) { m_fov = fov * 0.0174532925199432958f; }

// 180672BD0  cameracomponent.cpp:301
float CCameraComponent::GetNearFOVInDeg() const { return m_nearFov * 57.2957795130823209f; }

// 180672BE0  cameracomponent.cpp:307
void CCameraComponent::SetNearFOVInDeg(float fov) { m_nearFov = fov * 0.0174532925199432958f; }

// 1806731B0  cameracomponent.cpp:313
void CCameraComponent::UpdateSceneCamera() { m_cameraHandle.ModifyOriginal().SetFOV(m_fov, CSimpleCamera::EFOV_All); }

// 1806731F0  cameracomponent.cpp:320
CSceneCamera& CCameraComponent::ModifySceneCamera() { return m_cameraHandle.ModifyOriginal(); }

// 18067B670  cameracomponent.cpp:326
const CSceneCamera& CCameraComponent::ReadSceneCamera() const { return m_cameraHandle.ReadOriginal(); }

// 18068A5B0  cameracomponent.cpp:332
void CCameraComponent::SetPreviousCamera(TEntityHandle<CEntity> camera) {
    m_previousCamera = camera;
    const TEntityHandle<CEntity> previous = m_previousCamera;
    if (CEntity* entity = previous.GetPtr()) {
        if (CCameraComponent* component = entity->GetComponent<CCameraComponent, 2>()) {
            m_previousCameraPos = component->ReadSceneCamera().m_position;
            m_previousCameraRot = component->ReadSceneCamera().m_angles.ToQuaternion();
            const CSceneCamera& picture = component->ReadSceneCamera();
            ModifySceneCamera() = picture;
        }
    }
}

// 180675E10  cameracomponent.cpp:351
bool CCameraComponent::OnEntityMove(const CEntityMoveEvent& _event) {
    if (_event.m_componentToIgnore != this)
        m_positionFractions = ndVec_tpl<float, 3>(0, 0, 0);
    return true;
}

// 180672BF0  cameracomponent.cpp:370
void CCameraComponent::SetSmoothStepFactor(uint32 factor) { m_smoothStepFactor = factor; }
