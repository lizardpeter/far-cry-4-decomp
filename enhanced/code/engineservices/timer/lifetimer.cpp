#include "code/engineservices/timer/lifetimer.h"

// P0037 (B0008). 1800DFB60
// Expired from now on, whatever the float's rounding does. The original goes back by a millionth of a second more than
// the life time, which is lost after 16 seconds of game time.
void CLifeTimer::Expire() {
    if (m_lifetime == -1.0f)  // UNLIMITED_LIFETIME: it never expires
        return;
    const float now = CTimer::GetInstance()->GetGameTime();
    float start = now - m_lifetime;
    for (float back = 1e-6f; now - start < m_lifetime; back *= 2.0f)
        start = now - m_lifetime - back;
    m_starttime = CTimeAbsolute(start);
}
