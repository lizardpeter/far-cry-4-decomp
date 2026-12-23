// CHighPerfTimer: the performance counter.
#pragma once
#include "fc4.h"

class CHighPerfTimer {
public:
    static const uint64 s_kfFrequency;
    static const double s_kfPeriod;

    static uint64 GetTimeValue();
    // Unsigned, so a counter that went back gives a huge time. The seconds are rounded to float.
    static __forceinline float GetDeltaInSeconds(uint64 from, uint64 to) { return (float)((double)(to - from) * s_kfPeriod); }
};
