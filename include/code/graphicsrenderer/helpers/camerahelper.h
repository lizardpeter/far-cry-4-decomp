// code/graphicsrenderer/helpers/camerahelper.h (partial)
#pragma once
#include "code/graphicstoolbox/camera/simplecamera.h"
#include "code/graphicstoolbox/controlcamera.h"

class CSceneCamera;

class CSceneRendererConfig {
public:
    char unk_00[0x34];
    // A distance, and what everything beyond it is divided by.
    ndVec_tpl<float, 2> m_rangeDepthCompression;
};

class CCameraHelper {
public:
    // The game's camera to the renderer's.
    static void ConvertSceneToControlCamera(const CSimpleCamera& sceneCamera, CControlCamera& controlCamera,
                                            const ndVec_tpl<float, 2>& viewportSize, float pixelAspectRatio,
                                            const Matrix44_tpl<float>* safeAreaZoomMatrix);
    static void ApplyCullingCameraAdjustments(CControlCamera& cullingCamera, const CControlCamera& renderCamera,
                                              const CSceneRendererConfig& sceneRendererConfig);
    static void ComputeUnderWater(CSceneCamera& camera, float deltaTime);
    // The horizontal field of view that shows as much vertically as widescreenFOV does in 16:9.
    static float GetAspectAdjustedFOVFromWidescreenFOV(float widescreenFOV, float viewportAspectRatio);
};
