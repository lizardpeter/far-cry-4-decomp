// code/graphicstoolbox/controlcamera.h (partial): a camera that can be set.
#pragma once
#include "code/graphicstoolbox/camera.h"

class CControlCamera : public CCamera {
public:
    CControlCamera();
    CControlCamera(const CControlCamera& camera);
    CControlCamera& operator=(const CControlCamera& camera);

    void SetViewportResolution(float viewportWidth, float viewportHeight);
    void SetDirection(const ndVec_tpl<float, 3>& direction);
    void SetUp(const ndVec_tpl<float, 3>& up);
    // Derives every matrix, vector and frustum plane.
    void Update(bool invertDepth);

    __forceinline void SetProjectionType(ProjectionType type) { m_projType = type; }
    __forceinline void SetPosition(const ndVec_tpl<float, 3>& position) { m_position = position; }
    void SetUseAngles(bool useAngles);
    __forceinline void SetZMin(float distance) { m_nearClipDistance = distance; }
    __forceinline void SetZMax(float distance) { m_farClipDistance = distance; }
    __forceinline void SetProjRatio(float ratio) { m_projectionRatio = ratio; }
    __forceinline void SetFOV(float fov) { m_fov = fov; }
    __forceinline void SetNearFOV(float fov) { m_nearFOV = fov; }
    __forceinline void SetZoomMatrix(const Matrix44_tpl<float>& zoom) { m_zoomMatrix = zoom; }
    __forceinline const Matrix44_tpl<float>& GetZoomMatrix() const { return m_zoomMatrix; }

private:
    float m_viewSurfaceX;  // the size of an orthogonal view
    float m_viewSurfaceZ;
    Matrix44_tpl<float> m_zoomMatrix;  // applied after the projection: a part of the screen, or the safe area
    ndVec_tpl<float, 3> m_userDirection;
    ndVec_tpl<float, 3> m_userUp;

    static const float s_kfDefaultZMax;
    static const float s_kfDefaultZMin;
    static const float s_kfDefaultFOV;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CControlCamera, m_viewSurfaceX, 0x3B0);
        FC4_OFFSET(CControlCamera, m_zoomMatrix, 0x3C0);
        FC4_OFFSET(CControlCamera, m_userDirection, 0x400);
    }
};
FC4_SIZE(CControlCamera, 0x420);

// Right-handed, depth 0 to 1. Fields of view in radians.
Matrix44_tpl<float> MatrixPerspectiveFovRH(float fFOVX, float fFOVY, float fNear, float fFar);
Matrix44_tpl<float> MatrixInversePerspectiveFovRH(float fFOVX, float fFOVY, float fNear, float fFar);
// tan of half the horizontal and vertical field of view
void GetHalfFovTanXY(float fovX, float aspectRatio, float& tanX, float& tanY);
// Shows only the part from `min` to `max` of a picture of `size` pixels, in all of it.
Matrix44_tpl<float> MatrixScreenZoom(const ndVec_tpl<int, 2>& min, const ndVec_tpl<int, 2>& max,
                                     const ndVec_tpl<int, 2>& size);
