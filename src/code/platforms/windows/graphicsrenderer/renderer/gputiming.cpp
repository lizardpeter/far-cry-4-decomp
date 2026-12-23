// The timing part of the PC's gputiming.cpp (the Xbox 360's is code/platforms/xenon/...). The queries aren't here yet.
#include "code/graphicsrenderer/renderer/gputiming.h"

namespace Gear {
namespace System {
void Sleep(uint32 milliseconds);
}
}  // namespace Gear

static const float kMaxFrameTime = 0.08f;

static __forceinline float Min(float a, float b) { return a < b ? a : b; }
static __forceinline float Max(float a, float b) { return a > b ? a : b; }

// 1803C4C10
void CEnginePipelineTiming::PreStartRenderThread() {
    const uint64 now = CHighPerfTimer::GetTimeValue();
    m_main.m_time = CHighPerfTimer::GetDeltaInSeconds(m_mainStart, now);
    m_mainStart = now;
    m_lastMain = m_main;
    m_main = SMainFrame();
    m_gpuSynchEvent.Reset();
}

// 1803C4CA0
void CEnginePipelineTiming::WaitForGpuSynchEvent() {
    const uint64 start = CHighPerfTimer::GetTimeValue();
    m_gpuSynchEvent.WaitUntilDone();
    m_main.m_waitForGpu += CHighPerfTimer::GetDeltaInSeconds(start, CHighPerfTimer::GetTimeValue());
}

// 1803C4D00
void CEnginePipelineTiming::SynchMainToTargetNextGpuFrame() {
    const uint64 start = CHighPerfTimer::GetTimeValue();

    // The engine thread sleeps for what the GPU or the render thread needs longer than it
    const float mainWork = Max(m_lastMain.m_time - (m_lastMain.m_waitForGpu + m_lastMain.m_waitForRender), 0.0f);
    const float gpuAhead = Min(m_averageGpuFrameTime - mainWork, kMaxFrameTime);
    const float renderAhead =
        Min(m_lastRender.m_time - (m_lastRender.m_idle + m_lastRender.m_waitForGpu) - mainWork, kMaxFrameTime);
    const float sleepTime = Max(gpuAhead, renderAhead);
    if (sleepTime > 0.003f)
        Gear::System::Sleep((uint32)(long long)((sleepTime - 0.002f) * 1000.0f));

    m_main.m_waitForGpu += CHighPerfTimer::GetDeltaInSeconds(start, CHighPerfTimer::GetTimeValue());
}

// 1803C4DE0
void CEnginePipelineTiming::RenderThreadJustStarted() {
    m_render.m_idle = CHighPerfTimer::GetDeltaInSeconds(m_renderEnd, CHighPerfTimer::GetTimeValue());
}

// 1803C6420
void CEnginePipelineTiming::SwapFrameRender() {
    m_lastRender = m_render;
    m_render = SRenderFrame();

    // Only a frame that waited for the GPU tells how long the GPU takes. Otherwise the estimate is let down.
    const float gpuFrameTime = m_lastRender.m_waitForGpu > 0.0001f ? Min(m_lastRender.m_time, kMaxFrameTime)
                                                                   : Max(m_averageGpuFrameTime * 0.5f, 0.0f);
    m_gpuFrameTimes[m_nextGpuFrameTime] = gpuFrameTime;
    m_nextGpuFrameTime = (m_nextGpuFrameTime + 1) % kHistorySize;

    float sum = 0.0f;
    for (float time : m_gpuFrameTimes)
        sum += time;
    m_averageGpuFrameTime = sum * (1.0f / kHistorySize);
}

// 1803C6650
void CEnginePipelineTiming::RenderThreadStopping() {
    m_render.m_time = CHighPerfTimer::GetDeltaInSeconds(m_renderEnd, CHighPerfTimer::GetTimeValue());
    SwapFrameRender();
    m_renderEnd = CHighPerfTimer::GetTimeValue();
}

// 1803C4A90  the Xbox 360's code/platforms/xenon/graphicsrenderer/renderer/gputiming.cpp:48
void CGPUTiming::ResetGpuWait() { m_gpuWait = 0.0f; }

// 1803C4AA0  ...:53
void CGPUTiming::AddFlipGpuWait(float time) { m_gpuWait += time; }
