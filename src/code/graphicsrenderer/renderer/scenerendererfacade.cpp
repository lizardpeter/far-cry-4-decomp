// Not here yet: creation and shutdown, SetLoopEnabled (180351B60), the command queues, callbacks and state queries.
#include "code/graphicsrenderer/renderer/scenerendererfacade.h"
#include "code/engineservices/engineservices.h"
#include "code/graphicsrenderer/device3d/renderdevice.h"
#include "code/graphicsrenderer/renderer/scenerenderer.h"

// Each function checks its thread first. The assertion on the result isn't in this build, the call is.
static __forceinline CSceneRenderer* GetRendererOnEngineThread() {  // our name
    CSceneRenderer* renderer = CSceneRenderer::GetInstance();
    CEngineServices::GetInstance()->IsEngineThread();
    return renderer;
}

// 1802FB0C0
bool SceneRendererFacade::HasRenderer() { return CSceneRenderer::GetInstance() != nullptr; }

// 1802FB0D0
bool SceneRendererFacade::GetIsFullscreen() {
    return CSceneRenderer::GetInstance() ? Device3D::CRenderDevice::GetInstance()->GetIsFullscreen() : false;
}

// 1802FB0F0
void SceneRendererFacade::ToggleFullscreen() {
    if (CSceneRenderer::GetInstance())
        CSceneRenderer::GetInstance()->ToggleFullscreen();
}

// 18030B5E0
void SceneRendererFacade::OnResize() {
    if (CSceneRenderer::GetInstance()) {
        CEngineServices::GetInstance()->IsEngineThread();
        Device3D::CRenderDevice::GetInstance()->OnResizeSwapChainSurfaces();
    }
}

// 180351BC0  code/graphicsrenderer/renderer/scenerendererfacade.cpp:157
void SceneRendererFacade::Render() {
    CSceneRenderer* renderer = GetRendererOnEngineThread();
    if (renderer->IsRenderOnce())
        renderer->SynchronizeAndRender(false);
}

// 180351C00  code/graphicsrenderer/renderer/scenerendererfacade.cpp:165
void SceneRendererFacade::Synchronize() { CSceneRenderer::GetInstance()->SynchronizeAndRender(true); }

// 180351C10  code/graphicsrenderer/renderer/scenerendererfacade.cpp:173
void SceneRendererFacade::SynchronizeAndFlush() {
    CSceneRenderer::GetInstance()->SynchronizeAndRender(true);
    CSceneRenderer::GetInstance()->SynchronizeAndRender(true);
}

// 18030B670  code/graphicsrenderer/renderer/scenerendererfacade.cpp:240
float SceneRendererFacade::GetVSynchWaitGPUFramePercent() {
    return GetRendererOnEngineThread()->GetVSynchWaitGPUFramePercent();
}

// 18030B6A0  code/graphicsrenderer/renderer/scenerendererfacade.cpp:250
float SceneRendererFacade::GetVSynchFrameRate() {
    if (!CSceneRenderer::GetInstance())
        return 1.0f / 30.0f;
    return GetRendererOnEngineThread()->GetVSynchFrameRate();
}

// 1802FB130  code/graphicsrenderer/renderer/scenerendererfacade.cpp:344
void SceneRendererFacade::BlockRenderThread(bool block) {
    using namespace Device3D;
    if (CSceneRenderer::GetInstance()) {
        if (block)
            CRenderDevice::SetDeviceAccessFallback(RTBlock::Free, RTBlock::Blocked, 200, RTBlock::Flip,
                                                   RTBlock::BlockedFromFlip);
        else
            CRenderDevice::SetDeviceAccessFallback(RTBlock::BlockedFromFlip, RTBlock::Flip, 0, RTBlock::Blocked,
                                                   RTBlock::Free);
    }
}
