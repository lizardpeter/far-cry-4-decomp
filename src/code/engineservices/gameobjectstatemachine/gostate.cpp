// code/engineservices/gameobjectstatemachine/gostate.cpp (partial)
#include "code/engineservices/gameobjectstatemachine/gostate.h"

// 18009AB60  code/engineservices/gameobjectstatemachine/gostate.cpp:181
// The track (1800B3860) gives a state no more time than it has left, and the rest of the frame to the state after it.
void CGOState::Update(IGOStateContext*, float dtFrame) {
    if (m_isPaused)
        return;
    if (m_duration <= 0.0f) {
        ++m_currentLoop;
        return;
    }
    float loop = (float)m_currentLoop;
    m_frameTimePercentStart = m_loopTimePercent + loop;
    m_loopTimePercent = dtFrame / m_duration + m_loopTimePercent;
    m_frameTimePercentEnd = m_loopTimePercent + loop;
    if (m_isLooping) {
        if (m_loopTimePercent > 1.0f) {
            m_currentLoop = (int)m_frameTimePercentEnd;
            m_loopTimePercent -= (float)(unsigned int)(long long)m_loopTimePercent;
            m_frameTimePercentEnd = (float)m_currentLoop + m_loopTimePercent;
        }
    } else if (m_loopTimePercent >= 1.0f) {
        m_loopTimePercent = 0.0f;
        float end = m_frameTimePercentEnd <= 0.0f ? 0.0f : m_frameTimePercentEnd;
        m_frameTimePercentEnd = end > 0.9999f ? 0.9999f : end;
        ++m_currentLoop;
    }
}
