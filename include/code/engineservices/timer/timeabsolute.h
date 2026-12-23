// CTimeAbsolute: a moment of game time, in float seconds.
#pragma once
#include "code/engineservices/timer/timer.h"

class CTimeAbsolute {
public:
    __forceinline CTimeAbsolute() : m_absoluteTime(0.0f) {}
    __forceinline CTimeAbsolute(float time) : m_absoluteTime(time) {}

    __forceinline float GetTime() const { return m_absoluteTime; }
    float GetRelativeTime() const;
    void SetRelativeTime(float relativeTime);

private:
    float m_absoluteTime;
};
FC4_SIZE(CTimeAbsolute, 4);
