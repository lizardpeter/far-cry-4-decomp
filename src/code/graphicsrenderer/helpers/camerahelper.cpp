// code/graphicsrenderer/helpers/camerahelper.cpp (partial)
#include "code/graphicsrenderer/helpers/camerahelper.h"
#include "code/graphicstoolbox/config/renderconfig.h"

FC4_CRT float tanf(float x);
FC4_CRT float atanf(float x);

// 18022B000  camerahelper.cpp:26
float CCameraHelper::GetAspectAdjustedFOVFromWidescreenFOV(float widescreenFOV, float viewportAspectRatio) {
    const CRenderConfig* config = CRenderConfig::GetInstance();
    if (config->m_overrideForceWidescreenFOV || !config->m_forceWidescreenFOV ||
        config->IsForceWidescreenNotMultimonitor())
        return widescreenFOV;
    return atanf(tanf(widescreenFOV * 0.5f) * viewportAspectRatio * (9.0f / 16.0f)) * 2.0f;
}

// 18023D8D0  camerahelper.cpp:39
void CCameraHelper::ConvertSceneToControlCamera(const CSimpleCamera& sceneCamera, CControlCamera& controlCamera,
                                                const ndVec_tpl<float, 2>& viewportSize, float pixelAspectRatio,
                                                const Matrix44_tpl<float>* safeAreaZoomMatrix) {
    controlCamera.SetProjectionType(sceneCamera.m_projectionType != CSimpleCamera::EProjectionType_Perspective
                                        ? CCamera::PROJTYPE_ORTHOGONAL
                                        : CCamera::PROJTYPE_PERSPECTIVE);
    float aspectRatio = viewportSize.x / viewportSize.y * pixelAspectRatio;
    // The overrides of CSimpleCamera::GetFOV are not looked at.
    float fov = GetAspectAdjustedFOVFromWidescreenFOV(sceneCamera.m_currentFOV.x, aspectRatio);
    float nearFOV = GetAspectAdjustedFOVFromWidescreenFOV(sceneCamera.m_currentNearFOV.x, aspectRatio);
    controlCamera.SetPosition(sceneCamera.m_position);
    controlCamera.SetUseAngles(false);
    controlCamera.SetDirection(sceneCamera.m_frontVector);
    controlCamera.SetUp(sceneCamera.m_upVector);
    controlCamera.SetZMin(sceneCamera.m_nearDistance);
    controlCamera.SetZMax(sceneCamera.m_farDistance);
    controlCamera.SetProjRatio(aspectRatio);
    controlCamera.SetFOV(fov);
    controlCamera.SetNearFOV(nearFOV);
    controlCamera.SetViewportResolution(sceneCamera.m_orthoWidth, sceneCamera.m_orthoHeight);
    if (safeAreaZoomMatrix)
        controlCamera.SetZoomMatrix(*safeAreaZoomMatrix);
    controlCamera.Update(false);
}

// 180235580  camerahelper.cpp:213
void CCameraHelper::ComputeCamVectorScalesAndOffset(const CControlCamera& camera,
                                                    CShaderParameter<ndVec_tpl<float, 3>>& scaleX,
                                                    CShaderParameter<ndVec_tpl<float, 3>>& scaleY,
                                                    CShaderParameter<ndVec_tpl<float, 3>>& offset) {
    float tanX, tanY;
    GetHalfFovTanXY(camera.GetFOV(), camera.GetProjectionRatio(), tanX, tanY);
    const ndVec_tpl<float, 3> right = -camera.GetLeftVector() * tanX;
    const ndVec_tpl<float, 3> up = camera.GetUpVector() * tanY;
    const ndVec_tpl<float, 3>& front = camera.GetFrontVector();
    const float zMax = camera.GetZMax();
    const Matrix44_tpl<float>& zoom = camera.GetZoomMatrix();
    const float invZoomX = 1.0f / zoom.m[0].x, invZoomY = 1.0f / zoom.m[1].y;
    const float offsetX = -(invZoomX * zoom.m[3].x), offsetY = -(invZoomY * zoom.m[3].y);
    scaleX = right * invZoomX * zMax;
    scaleY = up * invZoomY * zMax;
    offset = (right * offsetX + front + up * offsetY) * zMax;
}

// 18023DA10  camerahelper.cpp:260
void CCameraHelper::ApplyCullingCameraAdjustments(CControlCamera& cullingCamera, const CControlCamera& renderCamera,
                                                  const CSceneRendererConfig& sceneRendererConfig) {
    float divisor = sceneRendererConfig.m_rangeDepthCompression.y;
    if (divisor == 1.0f)
        return;
    float zMax = renderCamera.GetZMax();
    float start = sceneRendererConfig.m_rangeDepthCompression.x;
    if (zMax < start)
        start = zMax;
    cullingCamera.SetZMax((zMax - start) / divisor + start);
    cullingCamera.Update(false);
}
