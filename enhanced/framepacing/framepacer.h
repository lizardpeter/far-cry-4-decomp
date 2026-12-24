// When a frame starts: at the exact cadence of max_fps, and no earlier than the rest of the pipeline can use it. Both
// waits are one, on the engine thread, in CTimer::Update: the input is read right after it, so waiting costs no latency.
#pragma once

long long PerformanceTicks();  // QueryPerformanceCounter
long long PerformanceFrequency();

void WaitForFrameStart();

// The last frame's engine thread was `waited` seconds idle for the render thread, of `frameTime` in all. The next frames
// start later by what they would wait for anyway.
void ReportEngineIdle(double waited, double frameTime);
