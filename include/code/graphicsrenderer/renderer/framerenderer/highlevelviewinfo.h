// CHighLevelViewInfo (partial): a viewport's contexts and shader constants for one frame. The original's file names here
// are unknown.
#pragma once
#include "code/graphicsrenderer/renderer/framerenderer/rendercontext.h"
#include "code/graphicsrenderer/renderer/viewportshaderparameterprovider.h"

class CHighLevelViewInfo {
private:
    void UpdateViewportSize(const ndVec_tpl<int, 2>& size);

    ndVec_tpl<int, 2> m_size;  // our names, all of them
    char unk_0008[0x18];
    CRenderView2dContext m_view2d;
    CRenderView2dContext m_nearView2d;  // for the weapon and hands
    CRenderView3dContext m_view3d;
    CViewportShaderParameterProvider m_provider;
    CViewportShaderParameterProvider m_nearProvider;
    bool m_isSubResolution;
    ndVec_tpl<int, 2> m_renderSize;
    ndVec_tpl<int, 2> m_finalSize;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CHighLevelViewInfo, m_view3d, 0x180);
        FC4_OFFSET(CHighLevelViewInfo, m_nearProvider, 0x1540);
        FC4_OFFSET(CHighLevelViewInfo, m_finalSize, 0x1C4C);
    }
};

// Fills the viewport's private data: its cameras for this frame, from the game's camera
void UpdateViewportPrivateData(const CRenderView2dContext& view, const ndVec_tpl<int, 2>& viewportSize);
void InitializeControlCameraV2(CControlCamera& controlCamera, const CSceneCamera& sceneCamera,
                               const ndVec_tpl<int, 2>& viewportSize, const Matrix44_tpl<float>& safeAreaZoomMatrix);
// The constants of the pass for weapon and hands: the same view through the near field of view
void FrameViewCloneViewportProviderForNearZ(CViewportShaderParameterProvider& nearProvider,
                                            const CViewportShaderParameterProvider& provider,
                                            const CRenderView3dContext& view, const ndVec_tpl<float, 2>& jitterOffsets);
