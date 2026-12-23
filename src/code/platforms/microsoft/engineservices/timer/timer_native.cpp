#include "code/engineservices/timer/timer.h"
#include "windows_decls.h"

struct STimerVar {  // our name for the type
    long long m_timerCurrent;
    long long m_timerStart;
    double m_secsPerTick;
};
FC4_STATIC(STimerVar, s_timerVar);
FC4_STATIC(uint32, s_appLaunchTickCount) = GetTickCount();

// 1800E0F10
float GetMMTime() {
    s_timerVar.m_timerCurrent = GetTickCount();
    return (float)((double)(s_timerVar.m_timerCurrent - s_timerVar.m_timerStart) * s_timerVar.m_secsPerTick);
}

// 1800E0F50
float GetPerformanceCounterTime() {
    QueryPerformanceCounter((_LARGE_INTEGER*)&s_timerVar.m_timerCurrent);
    float time = (float)((double)(s_timerVar.m_timerCurrent - s_timerVar.m_timerStart) * s_timerVar.m_secsPerTick);
    return time < 0.0f ? 0.0f : time;
}

// 1800E0FA0  code/platforms/microsoft/engineservices/timer/timer_native.cpp:60
bool CTimer::Init() {
    _LARGE_INTEGER frequency;
    if (QueryPerformanceFrequency(&frequency)) {
        _LARGE_INTEGER start;
        QueryPerformanceCounter(&start);
        s_timerVar.m_timerStart = start.QuadPart;
        s_timerVar.m_secsPerTick = 1.0 / (double)frequency.QuadPart;
        m_pfnUpdate = GetPerformanceCounterTime;
    } else {
        s_timerVar.m_timerStart = GetTickCount();
        m_SecsPerTick = 0.001;
        m_pfnUpdate = GetMMTime;
    }
    Reset();
    return true;
}

// 1800E1060  code/platforms/microsoft/engineservices/timer/timer_native.cpp:89
unsigned int CTimer::GetElapsedTime(int& hours, int& minutes, int& seconds) const {
    const uint32 elapsed = GetTickCount() - s_appLaunchTickCount;
    hours = elapsed / 3600000;
    minutes = (elapsed - hours * 3600000) / 60000;
    seconds = (elapsed - hours * 3600000 - minutes * 60000) / 1000;
    return elapsed;
}
