// CLifeTimer: a duration and the game time it started at.
#pragma once
#include "code/engineservices/timer/timeabsolute.h"

class CLifeTimer {
public:
    CLifeTimer(float lifetime);

    void SetLifeTime(float lifetime);         // and starts again
    void SetMinimumLifeTime(float lifetime);  // starts again with `lifetime` if less than that is left
    float GetLifeTime() const;
    float GetTickCount() const;  // seconds since the start
    void SetCurrentTime(float time);
    void Reset();
    void Expire();
    bool HasExpired() const;

    static const float UNLIMITED_LIFETIME;

private:
    float m_lifetime;
    CTimeAbsolute m_starttime;
};
FC4_SIZE(CLifeTimer, 8);
