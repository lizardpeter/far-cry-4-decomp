// CSceneRenderer, as far as the engine thread's side of it is reconstructed.
#pragma once
#include "code/core/basic/singleton.h"

class CSceneRenderer {
    FC4_SINGLETON(CSceneRenderer)
    virtual ~CSceneRenderer();
    virtual void ToggleFullscreen();

    __forceinline bool IsRenderOnce() const { return m_renderOnce; }
    __forceinline float GetVSynchWaitGPUFramePercent() const { return m_vsynchWaitGPUFramePercent; }
    __forceinline float GetVSynchFrameRate() const { return m_vsynchFrameRate; }

protected:
    void SynchronizeAndRender(bool synchronizeOnly);

private:
    friend class SceneRendererFacade;
    friend struct CSceneRendererLayout;
    volatile bool m_renderOnce;  // false while the render thread loops by itself
    unsigned char unk_009[0x2B];
    float m_vsynchWaitGPUFramePercent;
    float m_vsynchWaitGPUFramePercentInThread;
    float m_vsynchFrameRate;  // the seconds of one refresh
};
struct CSceneRendererLayout {
    FC4_OFFSET(CSceneRenderer, m_vsynchWaitGPUFramePercent, 0x34);
    FC4_OFFSET(CSceneRenderer, m_vsynchFrameRate, 0x3C);
};
