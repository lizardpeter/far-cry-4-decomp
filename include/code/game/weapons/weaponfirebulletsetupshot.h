// code/game/weapons/weaponfirebulletsetupshot.h (partial): where a shot starts and where it goes.
#pragma once
#include "code/game/weapons/weaponfirebulletstrategy.h"

class CWeaponFireBulletSetupShot {
public:
    // Of a player in first person: from the camera, within the spread. quadrant: the pellet's
    // number, which decides its part of the spread.
    void SetupShot1st(CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndVec_tpl<float, 3>& pos, ndVec_tpl<float, 3>& dir,
                      unsigned int quadrant);

private:
    // Without a quadrant: turns the whole shot at random, and chooses the first quadrant for its pellets.
    void ApplyRandomAngleSpread(CWeaponFireBulletStrategy* strategy, CPawn* shooter, ndAngle3<float>& angles, unsigned int quadrant,
                                bool isApplied);
    ndAngle3<float> ComputeRandomShootDirFromQuadrant(CWeaponFireBulletStrategy* strategy, CPawn* shooter, unsigned int quadrant,
                                                      unsigned int firstQuadrant);

    int m_firstQuadrant;
};
