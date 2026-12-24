// code/game/pawn/beautifiers/pawnbeautifierridableentity.h (partial): the view of who drives, or rides, something.
#pragma once
#include "code/core/math/angle3.h"

class CPawn;
class CPhysComponent;

class CPawnBeautifierRidableEntity {  // a CPawnBeautifier
protected:
    // `lookAngles`: the view seen from the vehicle, before its limits.
    void ComputeCamLookAngles(float deltaTime, CPhysComponent* physComponent, ndAngle3<float>& lookAngles);

public:
    char unk_0[0x18];
    CPawn* m_pawn;
    char unk_20[0x12C - 0x20];
    float m_mouseLookX;  // the last value of the signal mouse_look, to the left and up
    float m_mouseLookY;
    float m_mouseLookSpeed;
};
FC4_OFFSET(CPawnBeautifierRidableEntity, m_mouseLookX, 0x12C);
FC4_OFFSET(CPawnBeautifierRidableEntity, m_mouseLookSpeed, 0x134);
