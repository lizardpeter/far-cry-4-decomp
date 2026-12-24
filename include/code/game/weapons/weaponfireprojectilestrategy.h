// code/game/weapons/weaponfireprojectilestrategy.h (partial): weapons that shoot things that fly.
#pragma once
#include "code/game/weapons/weaponfirebulletstrategy.h"

class CWeaponFireProjectileStrategy : public CWeaponFireBulletStrategy {
protected:
    void FindShootPosAndDir1st(CPawn* shooter, ndVec_tpl<float, 3>& pos, ndVec_tpl<float, 3>& dir);
};
