// SceneRendererFacade: what the engine thread sees of the renderer.
#pragma once
#include "fc4.h"

class SceneRendererFacade {
public:
    static bool HasRenderer();
    static bool GetIsFullscreen();
    static void ToggleFullscreen();
    static void OnResize();
    static void SetLoopEnabled(bool enabled);
    static void Render();
    static void Synchronize();
    static void SynchronizeAndFlush();
    static void BlockRenderThread(bool block);
    static float GetVSynchWaitGPUFramePercent();
    static float GetVSynchFrameRate();
};
