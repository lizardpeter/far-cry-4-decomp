// code/game/weapons/weapon.h (partial)
#pragma once
#include "code/core/math/vector.h"

class CWeapon {
public:
    ndVec_tpl<float, 3> GetCameraOffset() const;
    void SetCameraOffset(const ndVec_tpl<float, 3>& offset);
    ndVec_tpl<float, 3> GetCameraOffsetIronsight() const;
    void SetCameraOffsetIronsight(const ndVec_tpl<float, 3>& offset);
};
