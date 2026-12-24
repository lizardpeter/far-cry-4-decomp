// CPawnBeautifier: turns what a pawn wants into what its animation shows. Only what is reconstructed.
#pragma once
#include "code/core/math/angle.h"
#include "code/game/pawn/pawn.h"

// code/game/pawn/beautifiers/proceduralrecoil.h (partial): the recoil of a pawn seen from outside
class CProceduralRecoil {
public:
    void Update(float deltaTime, CPawn* pawn);

    char unk_00[0xB8 - 0x70];
};

class CPawnBeautifier : public CEntityComponent {
protected:
    void UpdateRecoil(float deltaTime);
    // Degrees a second from one frame's angle to the next one's, smoothed in previousSpeed.
    void ComputeAngularSpeed(float& previousSpeed, ndAngle<float> lastAngleValue, ndAngle<float> desiredAngleValue,
                             float deltaTime);

public:
    CPawn* m_pawn;
    void* m_beautifierComponent;
    ndAngle3<float> m_previousSwayAngles;
    ndAngle3<float> m_recoilLookAngles;
    ndAngle3<float> m_prevRecoilLookAngles;  // where the way there, or back, began
    float m_recoilYOffset;
    float m_prevRecoilYOffset;
    float m_recoilCounter;  // what is left of the time in which a shot's recoil is reached
    float m_recoilLength;
    float m_recoilRecoveryCounter;
    float m_recoilYOffsetRecoveryTimer;
    float m_recoilYOffsetTotalRecoveryTime;
    float m_recoilRecoveryLength;
    float m_recoilRollTimer;
    CProceduralRecoil m_proceduralRecoil;
};
struct CPawnBeautifierLayout {
    FC4_OFFSET(CPawnBeautifier, m_previousSwayAngles, 0x28);
    FC4_OFFSET(CPawnBeautifier, m_recoilYOffset, 0x4C);
    FC4_OFFSET(CPawnBeautifier, m_recoilRollTimer, 0x6C);
    FC4_SIZE(CPawnBeautifier, 0xB8);
};
