// code/game/weapons/mountedweapon.h (partial): guns that stand on something, vehicles included.
#pragma once
#include "code/engine/entity/entity.h"
#include "code/engine/input/curvehandle.h"

class CPawn;
class CWeapon;

class CMountedWeapon : public CEntityComponent {
public:
    static CMountedWeapon* GetCurrentMountedWeapon(CPawn* pawn);
    CPawn* GetUser();
    CWeapon* GetWeapon();

    char unk_18[8];
    struct SProperties {  // names ours
        char unk_0[0x408];
        TCurveHandle m_yawSensitivityCurve;
        char unk_418[8];
        TCurveHandle m_pitchSensitivityCurve;
    };
    SProperties* m_properties;
};
FC4_OFFSET(CMountedWeapon, m_properties, 0x20);
FC4_OFFSET(CMountedWeapon::SProperties, m_pitchSensitivityCurve, 0x420);
