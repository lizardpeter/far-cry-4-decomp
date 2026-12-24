#include "code/graphicsrenderer/renderer/framerenderer/highlevelviewinfo.h"
#include "latch/late_latch.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalInitializeControlCameraV2,
             "?InitializeControlCameraV2@@YAXAEAVCControlCamera@@AEBVCSceneCamera@@AEBV?$ndVec_tpl@H$01@@AEBU?$Matrix44_tpl@"
             "M@@@Z",
             CControlCamera& controlCamera, const CSceneCamera& sceneCamera, const ndVec_tpl<int, 2>& viewportSize,
             const Matrix44_tpl<float>& safeAreaZoomMatrix);
FC4_ORIGINAL(void, OriginalCloneForNearZ,
             "?FrameViewCloneViewportProviderForNearZ@@YAXAEAVCViewportShaderParameterProvider@@AEBV1@"
             "AEBVCRenderView3dContext@@AEBV?$ndVec_tpl@M$01@@@Z",
             CViewportShaderParameterProvider& nearProvider, const CViewportShaderParameterProvider& provider,
             const CRenderView3dContext& view, const ndVec_tpl<float, 2>& jitterOffsets);

// P0052 (B0115). 180292130
// The one place where the renderer takes the direction from the game's camera, on the render thread. Everything it draws a
// frame with comes from here: matrices, culling, shadows, next frame's previous camera.
void InitializeControlCameraV2(CControlCamera& controlCamera, const CSceneCamera& sceneCamera,
                               const ndVec_tpl<int, 2>& viewportSize, const Matrix44_tpl<float>& safeAreaZoomMatrix) {
    if (!LateLatchIsPlayers(sceneCamera)) {
        OriginalInitializeControlCameraV2(controlCamera, sceneCamera, viewportSize, safeAreaZoomMatrix);
        return;
    }
    CControlCamera simulated = controlCamera;
    OriginalInitializeControlCameraV2(simulated, sceneCamera, viewportSize, safeAreaZoomMatrix);
    alignas(16) char copy[sizeof(CSceneCamera)];  // the game may own the camera itself in the next frame
    memcpy(copy, &sceneCamera, sizeof(copy));
    CSceneCamera& turned = *reinterpret_cast<CSceneCamera*>(copy);
    LateLatchTurn(sceneCamera, turned.m_frontVector, turned.m_upVector);
    OriginalInitializeControlCameraV2(controlCamera, turned, viewportSize, safeAreaZoomMatrix);
    simulated.Update(true);  // as UpdateViewportPrivateData does for the rendering camera
    LateLatchDrawn(controlCamera, simulated);
}

// P0053 (B0115). 18029A980
// Weapon and hands stand in the world where the simulation put them for its own view. Drawn through that view they are on
// the screen where they would be if they had turned with the player; through the turned one they would lag behind, and
// sights would leave the middle of the screen.
void FrameViewCloneViewportProviderForNearZ(CViewportShaderParameterProvider& nearProvider,
                                            const CViewportShaderParameterProvider& provider,
                                            const CRenderView3dContext& view, const ndVec_tpl<float, 2>& jitterOffsets) {
    LateLatchView simulated;
    if (!LateLatchSimulatedView(view, simulated)) {
        OriginalCloneForNearZ(nearProvider, provider, view, jitterOffsets);
        return;
    }
    nearProvider.CViewportShaderParameterProviderBase::operator=(provider);
    const ndVec4f& viewPoint = provider.m_viewPoint_ShadowProjDepthMin.m_value;
    const ndVec4f& fractions = provider.m_cameraPositionFractions_ZOffsetWS.m_value;
    nearProvider.SetCameraParameters(*simulated.camera, view.m_cullingCamera,
                                     ndVec_tpl<float, 3>(viewPoint.x, viewPoint.y, viewPoint.z),
                                     ndVec_tpl<float, 3>(fractions.x, fractions.y, fractions.z),
                                     simulated.camera->GetViewProjectionMatrix(), simulated.camera->GetProjectionMatrix(),
                                     jitterOffsets);
    nearProvider.SetPreviousCamera(*simulated.previous);

    alignas(16) static char s_view[sizeof(CRenderView3dContext)];  // render thread only
    memcpy(s_view, &view, sizeof(s_view));
    CRenderView3dContext& simulatedView = *reinterpret_cast<CRenderView3dContext*>(s_view);
    simulatedView.m_renderCamera = *simulated.camera;
    simulatedView.m_renderCameraPrevious = *simulated.previous;
    OriginalCloneForNearZ(nearProvider, nearProvider, simulatedView, jitterOffsets);
}
