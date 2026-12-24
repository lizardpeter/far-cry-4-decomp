// code/graphicsrenderer/helpers/camerahelper.h (partial)
#pragma once
#include "code/graphicstoolbox/camera/simplecamera.h"
#include "code/graphicsdatabase/scenegraph/scenerendererconfig.h"
#include "code/graphicstoolbox/controlcamera.h"
#include "code/graphicstoolbox/shaderhandler/shaderparameter.h"

class CSceneCamera;


class CCameraHelper {
public:
    // The game's camera to the renderer's.
    static void ConvertSceneToControlCamera(const CSimpleCamera& sceneCamera, CControlCamera& controlCamera,
                                            const ndVec_tpl<float, 2>& viewportSize, float pixelAspectRatio,
                                            const Matrix44_tpl<float>* safeAreaZoomMatrix);
    static void ApplyCullingCameraAdjustments(CControlCamera& cullingCamera, const CControlCamera& renderCamera,
                                              const CSceneRendererConfig& sceneRendererConfig);
    // The view ray through a point of the screen, x and y from -1 to 1, as x * scaleX + y * scaleY + offset; as long as it
    // takes to reach the far plane.
    static void ComputeCamVectorScalesAndOffset(const CControlCamera& camera,
                                                CShaderParameter<ndVec_tpl<float, 3>>& scaleX,
                                                CShaderParameter<ndVec_tpl<float, 3>>& scaleY,
                                                CShaderParameter<ndVec_tpl<float, 3>>& offset);
    static void ComputeUnderWater(CSceneCamera& camera, float deltaTime);
    // The horizontal field of view that shows as much vertically as widescreenFOV does in 16:9.
    static float GetAspectAdjustedFOVFromWidescreenFOV(float widescreenFOV, float viewportAspectRatio);
};
