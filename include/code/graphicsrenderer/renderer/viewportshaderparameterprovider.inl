// code/graphicsrenderer/renderer/viewportshaderparameterprovider.inl (partial)
#pragma once
#include "code/graphicsrenderer/renderer/viewportshaderparameterprovider.h"

FC4_CRT float tanf(float x);

// Moves the picture by an offset in clip space.
__forceinline Matrix44_tpl<float> MatrixJitter(float x, float y) {  // our name
    Matrix44_tpl<float> matrix;
    matrix.SetIdentity();
    matrix.m[3] = Gear::Vector4<float>(x, y, 0, 1);
    return matrix;
}

__forceinline Matrix44_tpl<float> WithoutTranslation(const Matrix44_tpl<float>& view) {  // our name
    Matrix44_tpl<float> matrix = view;
    matrix.SetRow(3, ndVec_tpl<float, 3>(0, 0, 0));
    return matrix;
}

// 180296530  viewportshaderparameterprovider.inl:33
template <typename PROVIDER, typename TEXTURE>
void CViewportShaderParameterProviderBase<PROVIDER, TEXTURE>::SetCameraParameters(
    const CControlCamera& renderCamera, const CControlCamera& cullingCamera, const ndVec_tpl<float, 3>& viewPoint,
    const ndVec_tpl<float, 3>& renderCameraPositionFractions, const Matrix44_tpl<float>& viewProjectionMatrix,
    const Matrix44_tpl<float>& projectionMatrix, const ndVec_tpl<float, 2>& jitterOffsets) {
    const Matrix44_tpl<float> jitter = MatrixJitter(jitterOffsets.x, jitterOffsets.y);
    const Matrix44_tpl<float> invJitter = MatrixJitter(-jitterOffsets.x, -jitterOffsets.y);
    const Matrix44_tpl<float> viewRotation = WithoutTranslation(renderCamera.GetViewMatrix());

    m_viewRotProjectionMatrix = jitter * (projectionMatrix * viewRotation);
    m_viewRotProjectionMatrix_Previous = projectionMatrix * viewRotation;  // until SetPreviousCamera
    m_viewMatrix = renderCamera.GetViewMatrix();
    m_invViewMatrix = renderCamera.GetViewMatrixInverse();
    m_cullingViewProjectionMatrix = cullingCamera.GetViewProjectionMatrix();
    m_viewProjectionMatrix = jitter * viewProjectionMatrix;
    m_projectionMatrix = jitter * projectionMatrix;
    m_invProjectionMatrix = renderCamera.GetProjectionMatrixInverse() * invJitter;

    m_viewPoint_ShadowProjDepthMin(0) = viewPoint.x;
    m_viewPoint_ShadowProjDepthMin(1) = viewPoint.y;
    m_viewPoint_ShadowProjDepthMin(2) = viewPoint.z;
    m_cameraPosition_DistanceScale(0) = renderCamera.GetPosition().x;
    m_cameraPosition_DistanceScale(1) = renderCamera.GetPosition().y;
    m_cameraPosition_DistanceScale(2) = renderCamera.GetPosition().z;
    m_cameraPosition_DistanceScale_Previous = m_cameraPosition_DistanceScale.m_value;
    m_cameraPositionFractions_ZOffsetWS(0) = renderCameraPositionFractions.x;
    m_cameraPositionFractions_ZOffsetWS(1) = renderCameraPositionFractions.y;
    m_cameraPositionFractions_ZOffsetWS(2) = renderCameraPositionFractions.z;
    m_cameraPositionFractions_ZOffsetWS(3) = 0.0f;
    m_cameraRight = -renderCamera.GetLeftVector();
    m_cameraDirection_FOVDeg(0) = renderCamera.GetFrontVector().x;
    m_cameraDirection_FOVDeg(1) = renderCamera.GetFrontVector().y;
    m_cameraDirection_FOVDeg(2) = renderCamera.GetFrontVector().z;
    m_cameraUp = renderCamera.GetUpVector();

    const float zMin = renderCamera.GetZMin(), zMax = renderCamera.GetZMax();
    const float range = zMax - zMin;
    m_cameraDistances(0) = zMin;
    m_cameraDistances(1) = zMax;
    m_cameraDistances(2) = range;
    m_cameraDistances(3) = 1.0f / range;
    const float invZOffset = 1.0f / m_projectionMatrix(3, 2);
    m_depthScale = ndVec4f(range * m_projectionMatrix(2, 2) * invZOffset, invZOffset * range, 0, 0);

    const float width = tanf(renderCamera.GetFOV() * 0.5f) * 2.0f * zMin;
    const float height = width / renderCamera.GetProjectionRatio();
    const float halfWidth = width * 0.5f, halfHeight = height * 0.5f;
    m_cameraNearPlaneSize(0) = width;
    m_cameraNearPlaneSize(1) = height;
    m_cameraNearPlaneSize(2) = __builtin_sqrtf(height * height + width * width);
    m_cameraNearPlaneSize(3) = __builtin_sqrtf(halfWidth * halfWidth + halfHeight * halfHeight + zMin * zMin);
    m_cameraDirection_FOVDeg(3) = renderCamera.GetFOV() * 57.2957795f;
}

// 180283C00  viewportshaderparameterprovider.inl
template <typename PROVIDER, typename TEXTURE>
void CViewportShaderParameterProviderBase<PROVIDER, TEXTURE>::SetPreviousCamera(const CControlCamera& camera) {
    m_viewRotProjectionMatrix_Previous = camera.GetProjectionMatrix() * WithoutTranslation(camera.GetViewMatrix());
    m_cameraPosition_DistanceScale_Previous(0) = camera.GetPosition().x;
    m_cameraPosition_DistanceScale_Previous(1) = camera.GetPosition().y;
    m_cameraPosition_DistanceScale_Previous(2) = camera.GetPosition().z;
}
