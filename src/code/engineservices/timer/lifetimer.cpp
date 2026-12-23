#include "code/engineservices/timer/lifetimer.h"

// Not here yet: RegisterProperties (1800E9990), Load, Save, LoadState and SaveState, all from the property macros.

const float CLifeTimer::UNLIMITED_LIFETIME = -1.0f;

// 1800E81A0  code/engineservices/timer/lifetimer.cpp:13
CLifeTimer::CLifeTimer(float lifetime) : m_lifetime(lifetime) { Reset(); }

// 1800E6040  code/engineservices/timer/lifetimer.cpp:23
void CLifeTimer::SetLifeTime(float lifetime) {
    m_lifetime = lifetime;
    Reset();
}

// 1800E6060  code/engineservices/timer/lifetimer.cpp:29
void CLifeTimer::SetMinimumLifeTime(float lifetime) {
    if (m_lifetime - GetTickCount() < lifetime)
        SetLifeTime(lifetime);
}

// 1802283C0  code/engineservices/timer/lifetimer.cpp:37
float CLifeTimer::GetLifeTime() const { return m_lifetime; }

// 1800E42A0  code/engineservices/timer/lifetimer.cpp:42
float CLifeTimer::GetTickCount() const { return m_starttime.GetRelativeTime(); }

// 1800E60A0  code/engineservices/timer/lifetimer.cpp:47
void CLifeTimer::SetCurrentTime(float time) { m_starttime.SetRelativeTime(time); }

// 1800E42C0  code/engineservices/timer/lifetimer.cpp:52
void CLifeTimer::Reset() { m_starttime = CTimeAbsolute(CTimer::GetInstance()->GetGameTime()); }

// 1800DFB60  code/engineservices/timer/lifetimer.cpp:57
void CLifeTimer::Expire() { m_starttime = CTimeAbsolute(m_starttime.GetTime() - (m_lifetime + 0.000001f)); }

// 1800E42E0  code/engineservices/timer/lifetimer.cpp:62
bool CLifeTimer::HasExpired() const {
    if (m_lifetime == UNLIMITED_LIFETIME)
        return false;
    return GetTickCount() >= m_lifetime;
}
