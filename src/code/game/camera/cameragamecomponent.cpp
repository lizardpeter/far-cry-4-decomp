// code/game/camera/cameragamecomponent.cpp (without the constructor, the destructor and the registration of properties)
#include "code/game/camera/cameragamecomponent.h"
#include "code/core/math/quat.h"
#include "code/game/pawn/pawn.h"

__forceinline void CCameraGameComponent::DeleteAllLookAts() {
    for (uint32 i = 0; i < m_lookAtInfo.Size(); i++)
        delete m_lookAtInfo[i];
    m_lookAtInfo.ClearAndFree();
}

__forceinline void CCameraGameComponent::LookAtVector::EraseAt(uint32 i) {
    ndVectorHelper helper;
    helper.m_data = reinterpret_cast<unsigned char**>(&m_data);
    helper.m_container = this;
    helper.m_smallVectorProperties = nullptr;
    helper.m_bigVectorProperties = &m_properties;
    helper.m_size = sizeof(SLookAt*);
    helper.LessItemsCopy(reinterpret_cast<unsigned char*>(m_data + i), 1);
}

// 1808657F0  code/game/camera/cameragamecomponent.cpp:50
void CCameraGameComponent::SetFocus(TEntityHandle<CEntity> entity) {
    DeleteAllLookAts();
    CCameraComponent::SetFocus(entity);
}

// 180870890  code/game/camera/cameragamecomponent.cpp:62
CCameraGameComponent::SLookAt* CCameraGameComponent::AddNoLookAt() {
    SLookAt* lookAt = new SLookAt;
    *static_cast<LookAtVector&>(m_lookAtInfo).MoreItems(m_lookAtInfo.End(), 1) = lookAt;
    return lookAt;
}

__forceinline void CCameraGameComponent::StartBlendAllToZero() {
    for (uint32 i = 0; i < m_lookAtInfo.Size(); i++) {
        SLookAt* lookAt = m_lookAtInfo[i];
        lookAt->m_targetWeight = 0.0f;
        lookAt->m_blendTimeRemaining = 1.0f;
        lookAt->m_startWeightBlend = lookAt->m_weight;
    }
}

// 180870900  code/game/camera/cameragamecomponent.cpp:125
void CCameraGameComponent::StopLookAt() {
    if (m_lookAtInfo.Size() && m_lookAtInfo[m_lookAtInfo.Size() - 1]->m_lookat) {
        StartBlendAllToZero();
        SLookAt* lookAt = AddNoLookAt();
        lookAt->m_weight = 0.0f;
        lookAt->m_targetWeight = 1.0f;
        lookAt->m_startWeightBlend = 0.0f;
    }
}

// 180865890  code/game/camera/cameragamecomponent.cpp:144
void CCameraGameComponent::UpdateLookAt(float deltaTime) {
    for (uint32 i = 0; i < m_lookAtInfo.Size(); i++) {
        SLookAt* lookAt = m_lookAtInfo[i];
        if (lookAt->m_blendTimeRemaining == 0.0f)
            continue;
        lookAt->m_blendTimeRemaining -= deltaTime;
        if (lookAt->m_blendTimeRemaining > 0.0f) {
            lookAt->m_weight = (lookAt->m_startWeightBlend - lookAt->m_targetWeight) * lookAt->m_blendTimeRemaining +
                               lookAt->m_targetWeight;
        } else if (lookAt->m_targetWeight == 0.0f) {
            delete lookAt;
            static_cast<LookAtVector&>(m_lookAtInfo).EraseAt(i);
            i--;
        } else {
            lookAt->m_weight = lookAt->m_targetWeight;
            lookAt->m_blendTimeRemaining = 0.0f;
            // Back at the camera's own rotation: nothing is left to blend.
            if (lookAt->m_weight == 1.0f && !lookAt->m_lookat)
                DeleteAllLookAts();
        }
    }
}

// 180865A50  code/game/camera/cameragamecomponent.cpp:189
void CCameraGameComponent::BlendLookAnglesWithLookAt(const ndVec_tpl<float, 3>& vOrigin,
                                                     Gear::Quaternion4<float>& quat) {
    if (!m_lookAtInfo.Size())
        return;
    Gear::Quaternion4<float> sum(0, 0, 0, 1);
    for (uint32 i = 0; i < m_lookAtInfo.Size(); i++) {
        SLookAt* lookAt = m_lookAtInfo[i];
        Gear::Quaternion4<float> rotation;
        if (lookAt->m_lookat) {
            ndVec_tpl<float, 3> pos;
            if (lookAt->m_entity.IsValid()) {
                TEntityHandle<CEntity> entity = CEntitySystem::GetInstance()->GetEntity(lookAt->m_entity);
                if (entity.GetPtr()) {
                    if (CPawn* pawn = entity.GetPtr()->GetComponent<CPawn, 3>())
                        pawn->GetBody().GetBodyPartPos(CPawnBody::BONE_HEAD, pos);
                    else
                        pos = entity.GetPtr()->GetPos();
                    lookAt->m_pos = pos;
                } else {
                    // It is gone: keep looking at where it was.
                    lookAt->m_entity = EntityId();
                    pos = lookAt->m_pos;
                }
            } else {
                pos = lookAt->m_pos;
            }
            ndVec_tpl<float, 3> direction = pos - vOrigin;
            direction.Normalize();
            ndAngle3<float> angles;
            angles.SetFromDir(direction);
            rotation = angles.ToQuaternion();
        } else {
            rotation = quat;
        }
        const float weight = lookAt->m_weight;
        if (i == 0) {
            sum = Gear::Quaternion4<float>(weight * rotation.x, weight * rotation.y, weight * rotation.z,
                                           weight * rotation.w);
        } else {
            // Of a rotation's two quaternions, the one on the side of the sum so far.
            float dot = (sum.y * rotation.y + sum.w * rotation.w) + (sum.x * rotation.x + sum.z * rotation.z);
            const float side = dot >= 0.0f ? weight : -weight;
            sum = Gear::Quaternion4<float>(sum.x + rotation.x * side, sum.y + rotation.y * side,
                                           sum.z + rotation.z * side, sum.w + rotation.w * side);
        }
    }
    sum.Normalize();
    quat = sum;
}
