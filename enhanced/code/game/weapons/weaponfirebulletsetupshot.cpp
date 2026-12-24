#include "code/game/weapons/weaponfirebulletsetupshot.h"
#include "code/game/weapons/shotturn.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalSetupShot1st,
             "?SetupShot1st@CWeaponFireBulletSetupShot@@QEAAXPEAVCWeaponFireBulletStrategy@@PEAVCPawn@@AEAV?$ndVec_tpl@M$02@@2I@Z",
             CWeaponFireBulletSetupShot* self, CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndVec_tpl<float, 3>& pos,
             ndVec_tpl<float, 3>& dir, unsigned int quadrant);

// P0102 (B0219). 180D5D480
// The original shoots along the camera, sights or reticle as they were in the last frame. All of these turn with the view,
// so the shot is turned as a whole, spread included; it starts at the eye, which stays.
void CWeaponFireBulletSetupShot::SetupShot1st(CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndVec_tpl<float, 3>& pos,
                                              ndVec_tpl<float, 3>& dir, unsigned int quadrant) {
    OriginalSetupShot1st(this, strategy, shooter, pos, dir, quadrant);
    ShotTurn turn;
    if (!strategy->m_isTargetGiven && GetShotTurn(*shooter, turn))
        Turn(dir, shooter->GetEffectiveData().m_lookAngles[2].m_value, turn);
}
