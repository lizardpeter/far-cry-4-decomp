#include "code/graphicsrenderer/renderer/gputiming.h"
#include "framepacing/framepacer.h"

// P0031 (B0095, B0106). 1803C4D00
// The original sleeps here for an estimate from half a second of frames, to whole milliseconds and the system's timer
// tick, 78 ms at most. The engine thread's wait is now at the start of its next frame, exact, and as long as it was
// really idle.
void CEnginePipelineTiming::SynchMainToTargetNextGpuFrame() {
    ReportEngineIdle(m_lastMain.m_waitForRender, m_lastMain.m_time);
}
