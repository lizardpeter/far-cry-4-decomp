// code/game/camera/camerapawncomponent.cpp (without the constructor and the registration of properties)
#include "code/game/camera/camerapawncomponent.h"
#include "code/core/math/math.h"
#include "code/core/math/matrix.h"
#include "code/game/camera/camerashakeandrumblecomponent.h"
#include "code/game/pawn/pawnbeautifiercomponent.h"
#include "code/game/pawn/pawnevent.h"
#include "code/physics/physworld.h"

static const float kNoiseFOVAmplitude = 0.15f;  // radians, and radians a second
static const float kBeautifierOffsetDamping = 0.3f;

static __forceinline ndVec_tpl<float, 3> Frac(const ndVec_tpl<float, 3>& v) {
    return ndVec_tpl<float, 3>(ndFrac(v.x), ndFrac(v.y), ndFrac(v.z));
}

// 18085D7A0  camerapawncomponent.h:79
void CCameraPawnComponent::UpdateCurrentFOV() {
    m_currentFOV = m_fov;
    m_currentNearFOV = m_nearFov;
}

// 180871490  camerapawncomponent.cpp:227
void CCameraPawnComponent::SetFocus(TEntityHandle<CEntity> targetEntity) {
    if (GetFocus().IsValid()) {
        TEntityHandle<CEntity> oldTarget = CEntitySystem::GetInstance()->GetEntity(GetFocus());
        if (oldTarget.GetPtr())
            oldTarget.GetPtr()->Unbind(m_entity.GetPtr()->m_ID, 3);
    }
    CCameraGameComponent::SetFocus(targetEntity);
    if (targetEntity.GetPtr())
        targetEntity.GetPtr()->Bind(m_entity, m_boneName, 0, false, 3);
    m_entity.GetPtr()->SetLocalPos(ndVec_tpl<float, 3>(0, 0, 0));
    m_entity.GetPtr()->SetLocalAngles(ndAngle3<float>::Angle3Zero);
    if (m_blendTime <= m_gotoFirstPersonTime)
        GotoFirstPerson();
}

// 18086B6A0  camerapawncomponent.cpp:257
void CCameraPawnComponent::GotoFirstPerson() {
    m_hasGoneToFirstPerson = true;
    CPawn* pawn = GetAttachedPawn();
    if (pawn && !pawn->IsFirstPerson())
        pawn->SetFirstPerson(true);
}

// 180866760  camerapawncomponent.cpp:269
CPawn* CCameraPawnComponent::GetAttachedPawn() {
    if (!GetFocus().IsValid())
        return nullptr;
    TEntityHandle<CEntity> target = CEntitySystem::GetInstance()->GetEntity(GetFocus());
    if (!target.GetPtr())
        return nullptr;
    return DynamicCast<CPawn, 3>(target.GetPtr()->GetComponent<CGameObject, 2>());
}

// 18086B6E0  camerapawncomponent.cpp:286
void CCameraPawnComponent::UpdateCameraOffsetModifiers(float deltaTime, CPawn* pawn) {
    if (!pawn->GetSkills().m_doBlendCameraBeautifierOffset)
        return;
    CPawnDataContainer& desired = pawn->GetDesiredData();
    CPawnDataContainer& effective = pawn->GetWritableEffectiveData();
    const ndAngle3<float> target = desired.m_targetCameraBeautifierOffset;
    ndAngle3<float> offset = target;
    // BeautifierMaths::DampIIR
    float total = deltaTime + kBeautifierOffsetDamping;
    if (total != 0.0f)
        offset = (target * deltaTime + desired.m_cameraBeautifierOffset * kBeautifierOffsetDamping) * (1.0f / total);
    if ((offset - target).IsZero()) {
        pawn->GetSkills().m_doBlendCameraBeautifierOffset = false;
        offset = target;
    }
    desired.m_cameraBeautifierOffset = offset;
    effective.m_cameraBeautifierOffset = offset;
}

// 180871670  camerapawncomponent.cpp:307
void CCameraPawnComponent::UpdateCameraOffset(float deltaTime, CPawn* pawn) {
    const ndVec_tpl<float, 3> zero(0, 0, 0);
    CPawnSkills& skills = pawn->GetSkills();
    if (skills.m_internBool[0] & CPawnSkills::INTERN_CAMERA_OFFSET_FORCED) {
        m_cameraOffsetBlendTime = 0.0f;
        m_cameraOffset = pawn->GetWritableEffectiveData().m_cameraOffset;
        m_cameraOffsetPos = pawn->GetWritableEffectiveData().m_cameraPositionOffset;
    } else {
        CPawnDataContainer& desired = pawn->GetDesiredData();
        CPawnDataContainer& effective = pawn->GetWritableEffectiveData();
        const ndAngle3<float> offset = effective.m_cameraOffset;
        const ndVec_tpl<float, 3> offsetPos = effective.m_cameraPositionOffset;
        if (skills.m_cameraOffsetBlendTime != 0.0f && m_cameraOffsetBlendTime == 0.0f &&
            (offset != ndAngle3<float>::Angle3Zero || offsetPos != zero)) {
            // The pawn lets go of its offset: from here on it is blended out.
            m_cameraOffset = offset;
            m_cameraOffsetBlendAngle = offset;
            m_cameraOffsetPos = offsetPos;
            m_cameraOffsetBlendPos = offsetPos;
            m_cameraOffsetBlendTime = skills.m_cameraOffsetBlendTime;
            m_cameraOffsetBlendTimeTotal = skills.m_cameraOffsetBlendTime;
            skills.m_internBool[0] &= ~CPawnSkills::INTERN_CAMERA_OFFSET_FORCED;
            skills.m_cameraOffsetBlendTime = 0.0f;
            desired.SetCameraOffset(ndAngle3<float>::Angle3Zero, false);
            desired.m_cameraPositionOffset = zero;
            effective.SetCameraOffset(ndAngle3<float>::Angle3Zero, false);
            effective.m_cameraPositionOffset = zero;
        }
        if (m_cameraOffsetBlendTime == 0.0f) {
            m_cameraOffset = effective.m_cameraOffset;
            m_cameraOffsetPos = effective.m_cameraPositionOffset;
            m_cameraOffsetBlendTime = 0.0f;
        } else {
            m_cameraOffsetBlendTime -= deltaTime;
            if (m_cameraOffsetBlendTime > 0.0f) {
                float blend = 1.0f - m_cameraOffsetBlendTime / m_cameraOffsetBlendTimeTotal;
                blend = blend > 0.0f ? blend : 0.0f;
                blend = blend > 1.0f ? 1.0f : blend;
                if (m_cameraOffset != ndAngle3<float>::Angle3Zero)
                    m_cameraOffset =
                        (ndAngle3<float>::Angle3Zero - m_cameraOffsetBlendAngle) * blend + m_cameraOffsetBlendAngle;
                if (m_cameraOffsetBlendPos != zero)
                    m_cameraOffsetPos = m_cameraOffsetBlendPos * (1.0f - blend);
            } else {
                m_cameraOffset = ndAngle3<float>::Angle3Zero;
                m_cameraOffsetPos = zero;
                m_cameraOffsetBlendTimeTotal = 0.0f;
                m_cameraOffsetBlendTime = 0.0f;
                if (!(skills.m_internBool[0] & CPawnSkills::INTERN_CAMERA_OFFSET_FORCED)) {
                    skills.m_internBool[0] &= ~CPawnSkills::INTERN_CAMERA_OFFSET_FORCED;
                    skills.m_cameraOffsetBlendTime = 0.0f;
                }
            }
        }
    }

    const TEntityHandle<CEntity> entity = pawn->GetEntity();
    if (const auto* shake = entity.GetPtr()->GetComponent<CCameraShakeAndPadRumbleComponent, 2>()) {
        m_cameraOffset += shake->m_cameraOffset;
        m_cameraOffsetPos += shake->m_cameraOffsetPos;
    }
    if (const auto* shake = entity.GetPtr()->GetComponent<CCinemaCameraShakeAndPadRumbleComponent, 2>())
        m_cameraOffset += shake->m_cameraOffset;
    m_cameraOffset += pawn->GetWritableEffectiveData().m_cameraShakeOffset;
    m_cameraOffset += pawn->GetWritableEffectiveData().m_cameraMarksmanSwayOffset;
    m_cameraOffset += pawn->GetWritableEffectiveData().m_cameraBeautifierOffset;
    m_cameraOffset[1].m_value += pawn->GetWritableEffectiveData().m_cameraRecoilOffset.m_value;
    m_cameraOffsetPos += pawn->GetWritableEffectiveData().m_cameraShakePositionOffset;
    m_cameraOffsetPos += pawn->GetWritableEffectiveData().m_cameraBeautifierPosOffset;
    if (auto* beautifier = pawn->GetEntity().GetPtr()->GetComponent<CPawnBeautifierComponent, 2>()) {
        for (Gear::SacRBTreeBase::TreeNodeBase* node = beautifier->FirstCameraModifier();
             node != beautifier->EndOfCameraModifiers(); node = Gear::SacRBTreeBase::TreeNodeBase::Successor(node)) {
            const auto& modifier = static_cast<CPawnBeautifierComponent::CameraModifierNode*>(node)->m_modifier;
            m_cameraOffset += modifier.m_rotation * modifier.m_activeFlag.m_easeRatio;
            m_cameraOffsetPos += modifier.m_position * modifier.m_activeFlag.m_easeRatio;
        }
    }
}

// 180861DC0  camerapawncomponent.cpp:417
void CCameraPawnComponent::UpdateCurrentFOV(CPawnFOV& baseFov, CPawnFOV& zoomFov, CPawnFOV& zoomX2Fov,
                                            float typicalFovValue, float& currentFovValue, float deltaTime,
                                            CPawn* pawn) {
    // Release asserts that each step stays within 0 to pi; nothing holds it there.
    currentFovValue = zoomX2Fov.Apply(zoomFov.Apply(baseFov.Apply(typicalFovValue)));
    if (const auto* shake = pawn->GetEntity().GetPtr()->GetComponent<CCinemaCameraShakeAndPadRumbleComponent, 2>())
        currentFovValue += shake->m_fovOffset;

    // While nothing zooms the noise walks to where its curve stands, then follows it; otherwise it walks back to 0, and
    // the target keeps the place to return to.
    float step = deltaTime * kNoiseFOVAmplitude;
    if (m_noiseFOVEnabled && baseFov.m_fovOverrideTransitionPercent == 0.0f &&
        zoomFov.m_fovOverrideTransitionPercent == 0.0f) {
        if (m_noiseTarget != 0.0f) {
            if (m_noiseCurrent < m_noiseTarget) {
                m_noiseCurrent += step;
                if (m_noiseCurrent >= m_noiseTarget) {
                    m_noiseCurrent = m_noiseTarget;
                    m_noiseTarget = 0.0f;
                }
            } else if (m_noiseCurrent > m_noiseTarget) {
                m_noiseCurrent -= step;
                if (m_noiseCurrent <= m_noiseTarget) {
                    m_noiseCurrent = m_noiseTarget;
                    m_noiseTarget = 0.0f;
                }
            } else {
                m_noiseTarget = 0.0f;
            }
        } else {
            m_noiseCurrent = m_noiseFOVGenerator.Get(m_noiseTimeCount) * 2.0f * kNoiseFOVAmplitude;
            m_noiseTimeCount += deltaTime;
        }
    } else {
        if (m_noiseTarget == 0.0f)
            m_noiseTarget = m_noiseCurrent;
        if (m_noiseCurrent > 0.0f) {
            m_noiseCurrent -= step;
            m_noiseCurrent = m_noiseCurrent > 0.0f ? m_noiseCurrent : 0.0f;
        } else if (m_noiseCurrent < 0.0f) {
            m_noiseCurrent += step;
            m_noiseCurrent = m_noiseCurrent < 0.0f ? m_noiseCurrent : 0.0f;
        }
    }
    currentFovValue += m_noiseCurrent;
}

// 18085D7C0  camerapawncomponent.cpp:498
void CCameraPawnComponent::SetFOVNoise(bool enable) {
    if (enable == m_noiseFOVEnabled)
        return;
    m_noiseFOVEnabled = enable;
    if (enable)
        m_noiseTarget = m_noiseFOVGenerator.Get(m_noiseTimeCount) * 2.0f * kNoiseFOVAmplitude;
}

// 18086B8C0  camerapawncomponent.cpp:527
void CCameraPawnComponent::Activate(ITerminal* terminal) {
    m_hasGoneToFirstPerson = false;
    if (m_currentTotalBlendTime <= m_gotoFirstPersonTime)
        GotoFirstPerson();
    if (terminal)
        terminal->AddInputListener(m_inputListener, "CameraPawnComponent");
    CCameraComponent::Activate(terminal);
}

// 18086B950  camerapawncomponent.cpp:546
void CCameraPawnComponent::CancelBlend() {
    GotoFirstPerson();
    CCameraComponent::CancelBlend();
}

// 18085EC30  camerapawncomponent.cpp:553
void CCameraPawnComponent::DeActivate() {
    CCameraComponent::DeActivate();
    CTerminalManager::GetInstance()->RemoveInputListener(m_inputListener);
}

// 180871E30  camerapawncomponent.cpp:561
void CCameraPawnComponent::Update(float deltaTime, EEntityUpdateFlags updateFlags) {
    if (!m_isUpdated)
        return;
    CPawn* pawn = GetAttachedPawn();
    if (!pawn || !pawn->GetEntity().GetPtr() || !pawn->GetEntity().GetPtr()->IsOkToUpdate())
        return;

    UpdateDebugOffset();
    UpdateCameraOffsetModifiers(deltaTime, pawn);
    UpdateCameraOffset(deltaTime, pawn);
    UpdateLookAt(deltaTime);

    // Positions are kept as a whole and a fractional part, which lose less far from the origin.
    ndVec_tpl<float, 3> position = m_useLockedPosition ? m_lockedPosition : m_entity.GetPtr()->GetPos();
    ndVec_tpl<float, 3> fraction = Frac(position);
    ndVec_tpl<float, 3> whole = position - fraction;
    fraction += m_positionFractions;

    Gear::Quaternion4<float> rotation;
    if (m_useLockedPosition)
        rotation = m_lockedCameraRotation;
    else
        pawn->GetBody().GetBodyPartRot(CPawnBody::BONE_CAMERA, rotation);
    BlendLookAnglesWithLookAt(position, rotation);
    rotation = rotation * m_cameraOffset.ToQuaternion();

    Gear::Vector4<float> offset =
        rotation.RotateVector(Gear::Vector4<float>(m_cameraOffsetPos.x, m_cameraOffsetPos.y, m_cameraOffsetPos.z, 0));
    const ndVec_tpl<float, 3> moved = ndVec_tpl<float, 3>(offset.x, offset.y, offset.z) + fraction;
    fraction = Frac(moved);
    whole += moved - fraction;
    position = fraction + whole;
    ndAngle3<float> angles;
    angles.SetFromMatrix(Matrix44_tpl<float>(rotation));

    if (m_active) {
        const ndVec_tpl<float, 3> unblended = position;
        if (m_blendTime > 0.0f) {
            BlendWithPreviousCamera(&position, &angles, deltaTime);
            if (m_blendTime <= m_gotoFirstPersonTime)
                GotoFirstPerson();
        } else if (!m_hasGoneToFirstPerson) {
            GotoFirstPerson();
        }
        if (position != unblended) {
            fraction = Frac(position);
            whole = position - fraction;
        }
    }

    CSceneCamera& sceneCamera = ModifySceneCamera();
    if (m_useLockedPosition) {
        // Stay on this side of whatever is between the locked position and where the offsets put the camera.
        const ndVector<CPhysEntity*>* skipped = nullptr;
        if (const CPhysComponent* physics =
                GetAttachedPawn()->GetEntity().GetPtr()->GetComponent<CPhysComponent, 2>())
            skipped = &physics->GetPhysEntities();
        CPhysCollisionFilter filter(0x2DBF, 0);
        ndVector<SPhysRayHit> hits;
        hits.m_data = nullptr;
        *reinterpret_cast<uint64*>(&hits.m_properties) = 0;
        ndVec_tpl<float, 3> direction = position - m_lockedPosition;
        CPhysWorld::GetInstance()->RayCast(m_lockedPosition, direction, hits, filter, skipped, 0x13);
        if (hits.Size()) {
            direction.Normalize();
            position = hits[0].point - direction * 0.1f;
            fraction = Frac(position);
            whole = position - fraction;
        }
        hits.ClearAndFree();
    }

    sceneCamera.m_position = position;
    sceneCamera.m_positionFractions = fraction - Frac(position);
    sceneCamera.m_positionFractions = sceneCamera.m_positionFractions - (position - Frac(position) - whole);
    sceneCamera.SetAngles(angles);

    UpdateCurrentFOV(pawn->GetSkills().m_baseFOV, pawn->GetSkills().m_zoomFOV, pawn->GetSkills().m_zoomX2FOV, m_fov,
                     m_currentFOV, deltaTime, pawn);
    if (m_enableSeparateNearFOV) {
        float nearFov = pawn->GetSkills().m_overrideNearBaseFov ? pawn->GetSkills().m_nearBaseFovOverride : m_nearFov;
        UpdateCurrentFOV(pawn->GetSkills().m_nearBaseFOV, pawn->GetSkills().m_nearZoomFOV,
                         pawn->GetSkills().m_nearZoomX2FOV, nearFov, m_currentNearFOV, deltaTime, pawn);
    }
    if (m_debugFOV > 0.0f) {
        sceneCamera.SetFOV(m_debugFOV, CSimpleCamera::EFOV_All);
    } else {
        sceneCamera.SetFOV(m_currentFOV, CSimpleCamera::EFOV_Current);
        sceneCamera.SetFOV(m_fov, CSimpleCamera::EFOV_Typical);
        sceneCamera.SetFOV(m_enableSeparateNearFOV ? m_currentNearFOV : m_currentFOV, CSimpleCamera::EFOV_Near);
    }

    if (sceneCamera.m_isUnderWater)
        pawn->GetSkills().m_internBool[0] |= CPawnSkills::INTERN_UNDER_WATER;
    else
        pawn->GetSkills().m_internBool[0] &= ~CPawnSkills::INTERN_UNDER_WATER;

    if (m_zoomNearDistanceOn) {
        m_nearDistance = m_zoomNearDistanceOverrideOn ? m_zoomNearDistanceOverride : m_zoomNearDistance;
        m_zoomNearDistanceOn = false;
    } else {
        m_nearDistance = m_closeUpNearDistanceOn ? m_closeUpNearDistance : m_pawnNearDistance;
    }

    pawn->GetEntity().GetPtr()->OnEvent(CPawnEvent("CameraUpdated", CPawnEvent::EVENT_CAMERA_UPDATED));
    CCameraComponent::Update(deltaTime, updateFlags);
}

// 18086BA10  camerapawncomponent.cpp:777
void CCameraPawnComponent::SetDebugOffset(const ndVec_tpl<float, 3>& vOffset) {
    m_debugOffset = vOffset;
    UpdateDebugOffset();
}

// 18086BA30  camerapawncomponent.cpp:784
void CCameraPawnComponent::SetDebugWeaponOffset(const ndVec_tpl<float, 3>& vOffset) {
    CPawn* pawn = GetAttachedPawn();
    if (!pawn)
        return;
    if (CWeapon* weapon = pawn->GetInventoryView()->GetEquippedWeapon()) {
        if (pawn->GetSkills().m_useIronSight)
            weapon->SetCameraOffsetIronsight(vOffset);
        else
            weapon->SetCameraOffset(vOffset);
    }
    UpdateDebugOffset();
}

// 180866880  camerapawncomponent.cpp:807
ndVec_tpl<float, 3> CCameraPawnComponent::GetDebugWeaponOffset() {
    CPawn* pawn = GetAttachedPawn();
    if (!pawn)
        return ndVec_tpl<float, 3>(0, 0, 0);
    ndVec_tpl<float, 3> offset(0, 0, 0);
    if (const CWeapon* weapon = pawn->GetInventoryView()->GetEquippedWeapon())
        offset = pawn->GetSkills().m_useIronSight ? weapon->GetCameraOffsetIronsight() : weapon->GetCameraOffset();
    return offset;
}

// 180866940  camerapawncomponent.cpp:833
void CCameraPawnComponent::UpdateDebugOffset() {
    CPawn* pawn = GetAttachedPawn();
    if (!pawn)
        return;
    ndVec_tpl<float, 3> offset(0, 0, 0);
    if (const CWeapon* weapon = pawn->GetInventoryView()->GetEquippedWeapon())
        offset = pawn->GetSkills().m_useIronSight ? weapon->GetCameraOffsetIronsight() : weapon->GetCameraOffset();
    offset += m_debugOffset;
    m_entity.GetPtr()->SetLocalPos(offset);
}

// 18085D810  camerapawncomponent.cpp:874
void CCameraPawnComponent::UnLockPosition() { m_useLockedPosition = false; }
