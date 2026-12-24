// code/graphicsrenderer/renderer/framerenderer/rendercontext.h (partial): what a pass needs to know of its viewport (2d)
// and its cameras (3d)
#pragma once
#include "code/graphicsdatabase/scenegraph/sceneviewport.h"

class CRenderView2dContext {
public:
    char unk_00[0x18];
    ndVec_tpl<int, 2> m_viewportPos;
    ndVec_tpl<int, 2> m_viewportSize;
    char unk_28[0x90 - 0x28];
    ndVec_tpl<float, 2> m_jitterOffsets;
    uint32 m_temporalRenderingFrameID;
    CSceneObjectHandle<CSceneViewport> m_viewportHandle;
    const CSceneViewport* m_viewport;
    CSceneViewportPrivateData* m_viewportPrivateData;
};
FC4_OFFSET(CRenderView2dContext, m_jitterOffsets, 0x90);
FC4_SIZE(CRenderView2dContext, 0xB0);

class CRenderView3dContext {
public:
    CControlCamera m_cullingCamera;
    CControlCamera m_renderCamera;
    CControlCamera m_renderCameraPrevious;
    char unk_C60[0xCC0 - 0xC60];
};
FC4_SIZE(CRenderView3dContext, 0xCC0);
