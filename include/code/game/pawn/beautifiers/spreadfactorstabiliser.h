// CSpreadFactorStabiliser: a part of a weapon's spread that goes away over a set time once its cause has ended.
#pragma once
#include "fc4.h"

class CSpreadFactorStabiliser {
public:
    CSpreadFactorStabiliser(float stabilisationTime);

    void SetSpreadFactor(float spreadFactor);
    void Update(float deltaTime);
    void ResetStabilisationCounter(float time);  // below 0: the last time again
    void UpdateStabilisationInfluence();

    float m_spreadFactor;
    float m_timeLeftCounter;
    float m_stabilisationTime;
    bool m_bSpreadSaved;
    float m_savedFactor;
};
FC4_SIZE(CSpreadFactorStabiliser, 0x14);

// code/game/pawn/beautifiers/spreaddata.h
class CSpreadData {
public:
    float m_baseSpread;
    float m_maxSpread;
};
