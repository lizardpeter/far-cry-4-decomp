// CEnginePipelineTiming: when the engine thread, the render thread and the GPU start and wait, and from that how long
// the engine thread sleeps before its next frame, so that it doesn't run ahead of them.
#pragma once
#include "code/core/basic/timer.h"

namespace Gear {
class Event {
public:
    void Reset();
    void SetDone();
    void WaitUntilDone();

private:
    void* m_impl;
};
}  // namespace Gear

class CEnginePipelineTiming {
public:
    void PreStartRenderThread();           // engine thread, about to start the render thread
    void WaitForGpuSynchEvent();           // engine thread: until the render thread's OnBeginFrame is through
    void SynchMainToTargetNextGpuFrame();  // engine thread
    void RenderThreadJustStarted();
    void RenderThreadStopping();
    void SwapFrameRender();

private:
    // Our names for the members
    struct SMainFrame {
        float m_time;
        float m_waitForRender;  // for the render thread to finish its last frame
        float m_waitForGpu;     // in the two functions above
    };
    struct SRenderFrame {
        float m_time;
        float m_waitForGpu;  // in CGPUTiming::OnBeginFrame
        float m_idle;        // from the end of a frame to the start of the next
    };
    static const unsigned int kHistorySize = 30;

    friend struct CEnginePipelineTimingLayout;
    SMainFrame m_main;
    SMainFrame m_lastMain;
    SRenderFrame m_render;
    SRenderFrame m_lastRender;
    float m_gpuFrameTimes[kHistorySize];
    float m_averageGpuFrameTime;
    unsigned int m_nextGpuFrameTime;
    Gear::Event m_gpuSynchEvent;
    uint64 m_mainStart;
    uint64 m_renderEnd;
};
FC4_SIZE(CEnginePipelineTiming, 0xC8);
struct CEnginePipelineTimingLayout {
    FC4_OFFSET(CEnginePipelineTiming, m_render, 0x18);
    FC4_OFFSET(CEnginePipelineTiming, m_averageGpuFrameTime, 0xA8);
    FC4_OFFSET(CEnginePipelineTiming, m_gpuSynchEvent, 0xB0);
    FC4_OFFSET(CEnginePipelineTiming, m_renderEnd, 0xC0);
};

class CGPUTiming {
public:
    void OnBeginFrame();                  // render thread
    void AddFlipGpuWait(float time);  // Present's duration
    void ResetGpuWait();

private:
    friend struct CGPUTimingLayout;
    unsigned char unk_000[0x28];
    CEnginePipelineTiming m_pipelineTiming;  // our name
    float m_gpuWait;
};
struct CGPUTimingLayout {
    FC4_OFFSET(CGPUTiming, m_gpuWait, 0xF0);
};
