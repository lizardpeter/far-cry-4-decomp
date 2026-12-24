// code/game/weapons/weaponfirebulletsetupshot.cpp (partial)
#include "code/game/weapons/weaponfirebulletsetupshot.h"
#include "code/core/math/matrix.h"
#include "code/core/math/vector3.h"
#include "code/game/gamemodes/services/gameservices.h"
#include "code/game/pawn/pawn.h"

FC4_CRT float powf(float x, float y);
float ndRandRange(float min, float max);

class CGraphicComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
};

// code/engine/entity/component/bindingcomponent.h
class CBindingComponent : public CEntityComponent {
public:
    void GetBindingOffsetTransform(Matrix44_tpl<float>& transform);
};

namespace Gear {
template <typename F>
class Vector3 {
public:
    void NormalizeAny();  // left alone if it is 0

    F x, y, z;
};
}  // namespace Gear

constexpr uint32 NO_BONE = 0xFFFFFFFF;
constexpr float TWO_PI = 6.2831855f, DEG_TO_RAD = 0.017453292f;

static __forceinline ndVec_tpl<float, 3> Rotate(const Gear::Quaternion4<float>& rotation, const ndVec_tpl<float, 3>& v) {  // our name
    Gear::Vector4<float> r = rotation.RotateVector(Gear::Vector4<float>(v.x, v.y, v.z, 0));
    return ndVec_tpl<float, 3>(r.x, r.y, r.z);
}
static __forceinline ndVec_tpl<float, 3> Unit(const ndVec_tpl<float, 3>& v) {  // our name
    return v * (1.0f / __builtin_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z));
}

// 180D5D480  weaponfirebulletsetupshot.cpp:164
// The camera's bone and the sights are those of the last animated frame.
void CWeaponFireBulletSetupShot::SetupShot1st(CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndVec_tpl<float, 3>& pos,
                                              ndVec_tpl<float, 3>& dir, unsigned int quadrant) {
    if (!strategy->m_weapon->GetEntity().GetPtr()->GetComponent<CGraphicComponent, 4>()) {
        dir = shooter->GetEntity().GetPtr()->GetAngles().ToDir();
        return;
    }
    if (strategy->m_isTargetGiven) {
        pos = strategy->m_originOffset + shooter->GetEntity().GetPtr()->GetPos();
        dir = Unit(strategy->m_target.GetWorldPos() - pos);
        return;
    }

    const CPawnDataContainer& data = shooter->GetEffectiveData();
    pos = shooter->GetBody().GetCachedCameraPartPos();
    Gear::Quaternion4<float> offset = data.m_cameraOffset.ToQuaternion();
    pos += Rotate(shooter->GetBody().GetCachedCameraPartRot() * offset, data.m_cameraPositionOffset);

    CWeapon* weapon = strategy->m_weapon;
    offset = data.m_cameraOffset.ToQuaternion();
    Gear::Quaternion4<float> rotation = shooter->GetBody().GetCachedCameraPartRot() * offset;
    ndAngle3<float> angles;
    if (weapon->m_pImpl->m_hasAimAngles) {
        dir = Rotate(rotation, weapon->m_pImpl->m_aimAngles.RotateVector(CPawnBody::FRONT_DIR));
        angles.SetFromDir(dir);
        rotation = angles.ToQuaternion();
    }

    if (!shooter->GetSkills().m_useIronSight) {
        angles.SetFromMatrix(Matrix44_tpl<float>(rotation));
    } else {
        const CStringID& bone = weapon->m_pImpl->m_commonWeaponProperties->m_ironsightBone;
        const CWeaponAttachmentComponent* reticle = weapon->GetReticleAttachment();
        ndVec_tpl<float, 3> target;
        if (reticle && reticle->IsReticleActive()) {
            reticle->GetReticleWorldPosition(target);
            dir = target - pos;
            reinterpret_cast<Gear::Vector3<float>&>(dir).NormalizeAny();
            angles.SetFromDir(dir);
        } else {
            bool isOnBone = false;
            if (bone != NO_BONE) {  // from the eye through the sight's bone, in the pawn's space
                ndVec_tpl<float, 3> eye;
                Gear::Quaternion4<float> eyeRotation;
                shooter->GetBody().GetBodyPartModelPos(CPawnBody::BONE_CAMERA, eye);
                shooter->GetBody().GetBodyPartModelRot(CPawnBody::BONE_CAMERA, eyeRotation);
                eye += Rotate(eyeRotation * data.m_cameraOffset.ToQuaternion(), data.m_cameraPositionOffset);
                isOnBone = weapon->m_pImpl->GetWeaponOrAttachementBoneLocalPos(bone, &target);
                if (isOnBone) {
                    Matrix44_tpl<float> binding;
                    reinterpret_cast<CBindingComponent*>(weapon->GetEntity().GetPtr()->m_binding)->GetBindingOffsetTransform(binding);
                    target = binding.TransformPoint(target);
                    ndVec_tpl<float, 3> direction = Unit(target - eye);
                    const Matrix44_tpl<float> world = shooter->GetEntity().GetPtr()->GetWorldMatrix();
                    angles.SetFromDir(Unit(world.TransformVector(direction)));
                }
            }
            if (!isOnBone)
                angles.SetFromMatrix(Matrix44_tpl<float>(rotation * shooter->GetEffectiveData().m_ironsightOffset.ToQuaternion()));
        }
    }

    if (strategy->GetProperties().m_useQuadrants) {
        ApplyRandomAngleSpread(strategy, shooter, angles, quadrant, true);
    } else {
        float spread = strategy->m_weapon->m_pImpl->m_currentBulletSpread;
        float power = strategy->GetProperties().m_spreadPower;
        float share = powf(ndRandFloat(), power);
        float radius = CPlayerParamsService::GetInstance()->GetBulletSpreadMultiplier() * (share * spread);
        float direction = ndRandRange(0.0f, TWO_PI);
        float cosine = cosf(direction), sine = sinf(direction);
        ndAngle3<float> turn(cosine * radius * DEG_TO_RAD, 0.0f, sine * radius * DEG_TO_RAD);
        Matrix44_tpl<float> a, b;
        a.SetRotationXYZ44(angles, ndVec_tpl<float, 3>(0, 0, 0));
        b.SetRotationXYZ44(turn, ndVec_tpl<float, 3>(0, 0, 0));
        a = a * b;
        angles.SetFromMatrix(a);
    }
    dir = angles.ToDir();
}

// 180D4F180  weaponfirebulletsetupshot.cpp:859
void CWeaponFireBulletSetupShot::ApplyRandomAngleSpread(CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndAngle3<float>& angles,
                                                        unsigned int quadrant, bool isApplied) {
    ndAngle3<float> turn;
    if (quadrant == 0) {
        UniformRandom& random = strategy->m_random;
        if (isApplied) {
            float yaw = strategy->GetProperties().m_scatterYaw;
            float pitch = strategy->GetProperties().m_scatterPitch;
            yaw = strategy->m_weapon->GetBonusWithWielder(shooter, EBonusAttribute_Accuracy, yaw, true);
            pitch = strategy->m_weapon->GetBonusWithWielder(shooter, EBonusAttribute_Accuracy, pitch, true);
            float direction = random.GetFloat() * TWO_PI;
            float a = random.GetFloat(), b = random.GetFloat();
            float yawShare = b > a ? b : a;
            a = random.GetFloat();
            b = random.GetFloat();
            float pitchShare = b > a ? b : a;
            float cosine = cosf(direction), sine = sinf(direction);
            turn.Set(sine * (pitch * 0.5f * pitchShare) * DEG_TO_RAD, 0.0f, cosine * (yaw * 0.5f * yawShare) * DEG_TO_RAD);
        }
        m_firstQuadrant = (int)(long long)(random.GetFloat() * 4.0f);
    } else if (isApplied) {
        turn = ComputeRandomShootDirFromQuadrant(strategy, shooter, quadrant, m_firstQuadrant);
    }
    if (isApplied) {
        Matrix44_tpl<float> a, b;
        a.SetRotationXYZ44(angles, ndVec_tpl<float, 3>(0, 0, 0));
        b.SetRotationXYZ44(turn, ndVec_tpl<float, 3>(0, 0, 0));
        a = a * b;
        angles.SetFromMatrix(a);
    }
}
