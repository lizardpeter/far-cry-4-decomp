// code/game/pawn/beautifiers/spreadfactorstabiliser.cpp
#include "code/game/pawn/beautifiers/spreadfactorstabiliser.h"

// 180B3F890  spreadfactorstabiliser.cpp:12  The argument isn't used.
CSpreadFactorStabiliser::CSpreadFactorStabiliser(float)
    : m_spreadFactor(0.0f), m_timeLeftCounter(0.0f), m_stabilisationTime(1.0f), m_bSpreadSaved(false), m_savedFactor(0.0f) {}

// 180B3F8B0  spreadfactorstabiliser.cpp:16
void CSpreadFactorStabiliser::SetSpreadFactor(float spreadFactor) {
    m_spreadFactor = spreadFactor;
    m_bSpreadSaved = false;
}

// 180B3F8C0  spreadfactorstabiliser.cpp:23
void CSpreadFactorStabiliser::Update(float deltaTime) {
    if (m_timeLeftCounter > 0.0f) {
        m_timeLeftCounter -= deltaTime;
        if (m_timeLeftCounter <= 0.0f)
            m_timeLeftCounter = 0.0f;
    }
}

// 180B3F8F0  spreadfactorstabiliser.cpp:40
void CSpreadFactorStabiliser::ResetStabilisationCounter(float time) {
    if (time < 0.0f) {
        m_timeLeftCounter = m_stabilisationTime;
    } else {
        m_timeLeftCounter = time;
        m_stabilisationTime = time;
    }
}

// 180B3F910  spreadfactorstabiliser.cpp:55
void CSpreadFactorStabiliser::UpdateStabilisationInfluence() {
    if (m_timeLeftCounter > 0.0f) {
        if (!m_bSpreadSaved) {
            m_savedFactor = m_spreadFactor;
            m_bSpreadSaved = true;
        }
        m_spreadFactor = m_savedFactor * m_timeLeftCounter / m_stabilisationTime;
    } else {
        m_spreadFactor = 0.0f;
        m_bSpreadSaved = false;
    }
}
