#include "code/core/basic/timer.h"
#include "windows_decls.h"

static uint64 QueryFrequency() {  // our name
    _LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    return frequency.QuadPart;
}

const uint64 CHighPerfTimer::s_kfFrequency = QueryFrequency();
const double CHighPerfTimer::s_kfPeriod = 1.0 / (double)QueryFrequency();

// 18005F2F0  code/platforms/microsoft/core/basic/timer_native.cpp:35
uint64 CHighPerfTimer::GetTimeValue() {
    _LARGE_INTEGER count;
    QueryPerformanceCounter(&count);
    return count.QuadPart;
}
