// The pad in use, read a thousand times a second by a thread of its own, so that a change has a time. XInput has none.
#pragma once
#include "external/microsoft/xinput.h"

namespace PadThread {
struct Sample {
    long long time;  // QueryPerformanceCounter's
    _XINPUT_GAMEPAD pad;
};
enum { SAMPLE_CAPACITY = 256, NO_PAD = -1 };

void Use(int pad);  // from now on this one. The first call with one starts the thread; it sleeps while there is none
long long GetSampleCount();                     // changes since the start
bool GetSample(long long number, Sample& out);  // false if it is one of the last SAMPLE_CAPACITY no more
void Look(int pad);  // what the thread does each time
}  // namespace PadThread
