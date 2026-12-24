#include "code/game/weapons/weaponfireprojectilestrategy.h"
#include "code/game/weapons/shotturn.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalFindShootPosAndDir1st,
             "?FindShootPosAndDir1st@CWeaponFireProjectileStrategy@@IEAAXPEAVCPawn@@AEAV?$ndVec_tpl@M$02@@1@Z",
             CWeaponFireProjectileStrategy* self, CPawn* shooter, ndVec_tpl<float, 3>& pos, ndVec_tpl<float, 3>& dir);

// P0102 (B0219). 180D61110
// Arrows, grenades and rockets start at the muzzle, which turns about the eye with the view.
void CWeaponFireProjectileStrategy::FindShootPosAndDir1st(CPawn* shooter, ndVec_tpl<float, 3>& pos, ndVec_tpl<float, 3>& dir) {
    OriginalFindShootPosAndDir1st(this, shooter, pos, dir);
    ShotTurn turn;
    if (!GetShotTurn(*shooter, turn))
        return;
    float yaw = shooter->GetEffectiveData().m_lookAngles[2].m_value;
    ndVec_tpl<float, 3> eye;
    shooter->GetBody().GetBodyPartPos(CPawnBody::BONE_CAMERA, eye);
    pos = pos - eye;
    Turn(pos, yaw, turn);
    pos = pos + eye;
    Turn(dir, yaw, turn);
}
