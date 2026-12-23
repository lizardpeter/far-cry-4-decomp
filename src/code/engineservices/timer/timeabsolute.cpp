#include "code/engineservices/timer/timeabsolute.h"

// 1800E4310  code/engineservices/timer/timeabsolute.cpp:10
float CTimeAbsolute::GetRelativeTime() const { return CTimer::GetInstance()->GetGameTime() - m_absoluteTime; }

// 1800E4330  code/engineservices/timer/timeabsolute.cpp:15
void CTimeAbsolute::SetRelativeTime(float relativeTime) {
    m_absoluteTime = CTimer::GetInstance()->GetGameTime() - relativeTime;
}
