#include "code/graphicsrenderer/renderer/gputiming.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "present/present.h"
#include "present/reflex.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalOnBeginFrame, "?OnBeginFrame@CGPUTiming@@QEAAXXZ", CGPUTiming* self);
FC4_ORIGINAL(void, OriginalPreStartRenderThread, "?PreStartRenderThread@CEnginePipelineTiming@@QEAAXXZ",
             CEnginePipelineTiming* self);

// P0044 (B0107). 1803EBC10
// The swap chain's waitable object keeps the GPU's queue at one frame, asleep. The original polled a query for that, or,
// with GPUMaxBufferedFrames 0, did nothing; it still does so where there is no such object.
void CGPUTiming::OnBeginFrame() {
    PresentWaitOnRenderThread();
    EnhancedReflexMarker(kReflexRenderSubmitStart);
    CRenderConfig* config = CRenderConfig::GetInstance();
    const uint32 maxBufferedFrames = config->m_GPUMaxBufferedFrames;
    if (PresentLimitsQueue())
        config->m_GPUMaxBufferedFrames = 0;
    OriginalOnBeginFrame(this);
    config->m_GPUMaxBufferedFrames = maxBufferedFrames;
}

// P0045. 1803C4C10, by the engine thread while the render thread is idle: the frame changes hands.
void CEnginePipelineTiming::PreStartRenderThread() {
    EnhancedReflexHandOver();
    OriginalPreStartRenderThread(this);
}
