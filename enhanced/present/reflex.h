// NVIDIA Reflex, for g_settings.reflex: the driver delays the start of a frame until the GPU can use it, and learns from
// the markers when each part ran. Nothing happens on other GPUs, or as long as nobody calls EnhancedReflexBeginFrame.
#pragma once

struct ID3D11Device;

enum EReflexMarker {  // NV_LATENCY_MARKER_TYPE
    kReflexSimulationStart, kReflexSimulationEnd, kReflexRenderSubmitStart, kReflexRenderSubmitEnd,
    kReflexPresentStart, kReflexPresentEnd, kReflexInputSample, kReflexTriggerFlash,
};

void EnhancedReflexInitialize(ID3D11Device* device);
// What a driver is asked, for a renderer that reaches it another way than nvapi64.dll and Direct3D.
struct ReflexDriver {
    int (*setMode)(bool on, bool boost);  // 0: done
    void (*sleep)();
    void (*mark)(EReflexMarker marker, unsigned long long frame);
};
void EnhancedReflexInitialize(const ReflexDriver& driver);

// Engine thread, at the start of a frame, after EnhancedWaitForPresent and before any limiter: sleeps as long as the driver
// says, gives the frame its number and marks its simulation's start.
void EnhancedReflexBeginFrame();
// Engine thread, while the render thread is idle: marks the simulation's end; the render thread's markers are for this
// frame from now on. (Called by P0045 in CEnginePipelineTiming::PreStartRenderThread.)
void EnhancedReflexHandOver();
// Simulation and input markers count for the engine thread's frame, submission and present for the render thread's.
void EnhancedReflexMarker(EReflexMarker marker);
bool EnhancedReflexIsOn();
unsigned long long EnhancedReflexRenderFrame();  // the number of the render thread's frame, 0 without Reflex
