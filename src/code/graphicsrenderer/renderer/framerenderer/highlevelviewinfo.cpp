// The view's part of a frame: the viewport's cameras and the constants made of them. The original's file is unknown (the
// PC MAP has no lines for these and the Xbox 360 builds don't have them); this name is ours.
#include "code/graphicsrenderer/renderer/framerenderer/highlevelviewinfo.h"
#include "code/graphicsdatabase/scenegraph/scenerendererconfig.h"
#include "code/graphicstoolbox/device3d/device3d.h"
#include "code/graphicsrenderer/helpers/camerahelper.h"
#include "code/graphicsrenderer/renderer/viewportshaderparameterprovider.inl"
#include "code/graphicstoolbox/config/renderconfig.h"

FC4_CRT float atanf(float x);

template void CViewportShaderParameterProviderBase<
    CViewportShaderParameterProvider, CShaderParameterIndirectTexture>::SetCameraParameters(const CControlCamera&,
    const CControlCamera&, const ndVec_tpl<float, 3>&, const ndVec_tpl<float, 3>&, const Matrix44_tpl<float>&,
    const Matrix44_tpl<float>&, const ndVec_tpl<float, 2>&);
template void CViewportShaderParameterProviderBase<
    CViewportShaderParameterProvider, CShaderParameterIndirectTexture>::SetPreviousCamera(const CControlCamera&);

// Gear::Vector2<float>::ZERO, which is private
extern __declspec(dllimport) const ndVec_tpl<float, 2> Vector2Zero __asm__("?ZERO@?$Vector2@M@Gear@@0V12@B");

// UpdateViewportPrivateData's static and the bit that says it is set
extern __declspec(dllimport) float s_oldGameTime
    __asm__("?m_oldGameTime@?L@??UpdateViewportPrivateData@@YAXAEBVCRenderView2dContext@@AEBV?$ndVec_tpl@H$01@@@Z@4MA");
extern __declspec(dllimport) uint32 s_oldGameTimeGuard
    __asm__("?$S9@?L@??UpdateViewportPrivateData@@YAXAEBVCRenderView2dContext@@AEBV?$ndVec_tpl@H$01@@@Z@4IA");

// 180292130
void InitializeControlCameraV2(CControlCamera& controlCamera, const CSceneCamera& sceneCamera,
                               const ndVec_tpl<int, 2>& viewportSize, const Matrix44_tpl<float>& safeAreaZoomMatrix) {
    ndVec_tpl<float, 2> size = {static_cast<float>(viewportSize.x), static_cast<float>(viewportSize.y)};
    if (sceneCamera.m_projectionType == CSimpleCamera::EProjectionType_Perspective) {
        const Device3D::SVideoMode& mode = Device3D::CRenderDevice::GetInstance()->GetVideoMode();
        float pixelAspectRatio =
            mode.fAspectRatio / (static_cast<float>(mode.iWidth) / static_cast<float>(mode.iHeight));
        CCameraHelper::ConvertSceneToControlCamera(sceneCamera, controlCamera, size, pixelAspectRatio,
                                                   &safeAreaZoomMatrix);
        return;
    }
    controlCamera.SetProjectionType(CCamera::PROJTYPE_ORTHOGONAL);
    controlCamera.SetPosition(sceneCamera.m_position);
    controlCamera.SetUseAngles(false);
    controlCamera.SetDirection(sceneCamera.m_frontVector);
    controlCamera.SetUp(sceneCamera.m_upVector);
    controlCamera.SetZMin(sceneCamera.m_nearDistance);
    controlCamera.SetZMax(sceneCamera.m_farDistance);
    controlCamera.SetProjRatio(size.x / size.y);
    controlCamera.SetFOV(sceneCamera.m_currentFOV.x);
    controlCamera.SetNearFOV(sceneCamera.m_currentNearFOV.x);
    controlCamera.SetViewportResolution(sceneCamera.m_orthoWidth, sceneCamera.m_orthoHeight);
    controlCamera.Update(false);
}

// 18029A720
void UpdateViewportPrivateData(const CRenderView2dContext& view, const ndVec_tpl<int, 2>& viewportSize) {
    const CSceneRendererConfig* sceneConfig = CSceneRendererConfig::ReadCopy();
    CSceneViewportPrivateData* data = view.m_viewport->m_privateDataHolder->Get<CSceneViewportPrivateData>();
    data->m_viewportPosition = view.m_viewportPos;
    data->m_viewportSize = view.m_viewportSize;
    if (!view.m_viewport->GetCameraHandle().IsCopyValid())
        return;

    CControlCamera camera;
    const ndVec_tpl<int, 2> end = {view.m_viewportPos.x + view.m_viewportSize.x,
                                   view.m_viewportPos.y + view.m_viewportSize.y};
    InitializeControlCameraV2(camera, view.m_viewport->GetCameraHandle().ReadCopy(), viewportSize,
                              MatrixScreenZoom(view.m_viewportPos, end, view.m_viewportSize));
    if (view.m_viewport->m_updateCullingCamera && CRenderConfig::GetInstance()->m_updateCullingCamera) {
        data->m_cullingCamera = camera;
        CCameraHelper::ApplyCullingCameraAdjustments(data->m_cullingCamera, camera, *sceneConfig);
    }
    if (view.m_viewport->m_updateRenderingCamera && CRenderConfig::GetInstance()->m_updateRenderCamera) {
        // One time for all viewports: with two, the second always sees no time pass and keeps its last value.
        const float gameTime = sceneConfig->m_synchedGameTime;
        if (!(s_oldGameTimeGuard & 1)) {
            s_oldGameTimeGuard |= 1;
            s_oldGameTime = gameTime;
        }
        float deltaTime = s_oldGameTime >= 0.0f ? gameTime - s_oldGameTime : 0.0f;
        s_oldGameTime = gameTime;
        camera.Update(true);
        data->m_renderPreviousCamera = data->m_renderCamera;
        if (deltaTime > 0.0f)
            data->m_gameDeltaTime = deltaTime;
        data->m_renderCamera = camera;
    }
}

// 18029A980
void FrameViewCloneViewportProviderForNearZ(CViewportShaderParameterProvider& nearProvider,
                                            const CViewportShaderParameterProvider& provider,
                                            const CRenderView3dContext& view, const ndVec_tpl<float, 2>& jitterOffsets) {
    nearProvider.CViewportShaderParameterProviderBase::operator=(provider);
    const CControlCamera& camera = view.m_renderCamera;
    if (camera.GetProjectionType() != CCamera::PROJTYPE_PERSPECTIVE)
        return;
    if (camera.GetNearFOV() != camera.GetFOV()) {
        float tanX, tanY;
        GetHalfFovTanXY(camera.GetNearFOV(), camera.GetProjectionRatio(), tanX, tanY);
        // Inverted depth: the clip distances are exchanged. No zoom matrix, unlike in CControlCamera::Update.
        const float zMin = camera.GetZMin(), zMax = camera.GetZMax();
        float fovY = atanf(tanY) * 2.0f;
        const Matrix44_tpl<float> projection = MatrixPerspectiveFovRH(atanf(tanX) * 2.0f, fovY, zMax, zMin);
        fovY = atanf(tanY) * 2.0f;
        const Matrix44_tpl<float> invProjection =
            MatrixInversePerspectiveFovRH(atanf(tanX) * 2.0f, fovY, zMax, zMin);
        const Matrix44_tpl<float> jitter = MatrixJitter(jitterOffsets.x, jitterOffsets.y);
        const Matrix44_tpl<float> invJitter = MatrixJitter(-jitterOffsets.x, -jitterOffsets.y);

        nearProvider.m_projectionMatrix = jitter * projection;
        nearProvider.m_invProjectionMatrix = invProjection * invJitter;
        nearProvider.m_viewProjectionMatrix = jitter * projection * camera.GetViewMatrix();
        nearProvider.m_viewRotProjectionMatrix = jitter * (projection * WithoutTranslation(camera.GetViewMatrix()));
        // With this frame's near field of view: a zoom shows in the world's motion vectors, not in the weapon's.
        nearProvider.m_viewRotProjectionMatrix_Previous =
            projection * WithoutTranslation(view.m_renderCameraPrevious.GetViewMatrix());
        nearProvider.m_cameraPosition_DistanceScale_Previous(0) = view.m_renderCameraPrevious.GetPosition().x;
        nearProvider.m_cameraPosition_DistanceScale_Previous(1) = view.m_renderCameraPrevious.GetPosition().y;
        nearProvider.m_cameraPosition_DistanceScale_Previous(2) = view.m_renderCameraPrevious.GetPosition().z;
    }
    nearProvider.m_cameraPositionFractions_ZOffsetWS(3) =
        camera.GetZMin() - CRenderConfig::GetInstance()->m_nearPassZMin;
}

// 1802A1A80
void CHighLevelViewInfo::UpdateViewportSize(const ndVec_tpl<int, 2>& size) {
    m_size = size;
    m_view2d.m_viewportSize = size;
    m_nearView2d.m_viewportSize = size;
    m_finalSize = size;
    const float width = static_cast<float>(size.x), height = static_cast<float>(size.y);
    m_provider.m_viewportSize = ndVec4f(width, height, 1.0f / width, 1.0f / height);
    m_nearProvider.m_viewportSize = ndVec4f(width, height, 1.0f / width, 1.0f / height);

    // The second time in this frame: the previous camera becomes this frame's too.
    UpdateViewportPrivateData(m_view2d, m_finalSize);
    m_view3d.m_cullingCamera = m_view2d.m_viewportPrivateData->m_cullingCamera;
    m_view3d.m_renderCamera = m_view2d.m_viewportPrivateData->m_renderCamera;
    // Without the near field of view and without position fractions, unlike in Initialize.
    CViewportShaderParameterProvider* const providers[] = {&m_provider, &m_nearProvider};
    for (CViewportShaderParameterProvider* provider : providers) {
        provider->SetCameraParameters(m_view3d.m_renderCamera, m_view3d.m_cullingCamera,
                                      m_view3d.m_cullingCamera.GetPosition(), ndVec_tpl<float, 3>(0, 0, 0),
                                      m_view3d.m_renderCamera.GetViewProjectionMatrix(),
                                      m_view3d.m_renderCamera.GetProjectionMatrix(), Vector2Zero);
    }
}
