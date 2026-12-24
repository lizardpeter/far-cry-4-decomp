// code/game/weapons/weapon.h (partial)
#pragma once
#include "code/engine/entity/entity.h"
#include "code/core/math/vector.h"
#include "virtualcall.h"

class CPawnFOV;

class CRecoilInfo {
public:
    ndAngle<float> m_deflection;
    ndAngle<float> m_leftNoise, m_rightNoise;
    float m_achieveRecoilTime;
    bool m_shot;
    ndAngle<float> m_leftRoll, m_rightRoll;
    float m_yOffset, m_maxYOffset;
    void* m_yOffsetCurve[2];
};
template <class T>
class CInterpolatingData {
public:
    T m_desired;
    T m_effective;
};

class CWeaponPropertiesCommon {
public:
    char unk_00[0x430];
    bool m_canFocusFire;
    bool m_canQuickFire;
    char unk_432[0x117C - 0x432];
    bool m_isMountedWeapon;
};
FC4_OFFSET(CWeaponPropertiesCommon, m_isMountedWeapon, 0x117C);

class CWeapon : public CEntityComponent {
public:
    CInterpolatingData<CRecoilInfo>& GetRecoil();
    CPawnFOV& GetIronsightFOV() const;
    const CWeaponPropertiesCommon* GetProperties() const;
    __forceinline bool BeingUsed() const { return CallVirtual<bool>(this, 0x160); }
    ndVec_tpl<float, 3> GetCameraOffset() const;
    void SetCameraOffset(const ndVec_tpl<float, 3>& offset);
    ndVec_tpl<float, 3> GetCameraOffsetIronsight() const;
    void SetCameraOffsetIronsight(const ndVec_tpl<float, 3>& offset);
};
