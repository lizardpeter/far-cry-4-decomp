// code/graphicstoolbox/camera.h (partial): a camera's matrices and what is derived from them. CControlCamera::Update
// fills all of it from the position, direction and lens.
#pragma once
#include "code/core/math/matrix.h"
#include "code/graphicstoolbox/cullingfrustum.h"

class CCamera {
public:
    enum ProjectionType { PROJTYPE_PERSPECTIVE, PROJTYPE_ORTHOGONAL };
    // The inverse of the view projection matrix: rows as in Matrix44_tpl.
    struct SProjectionCache {
        float inverseMatrix[16];
    };

    CCamera();

    __forceinline const ndVec_tpl<float, 3>& GetPosition() const { return m_position; }
    __forceinline const Matrix44_tpl<float>& GetViewMatrixPure() const { return m_viewMatrixPure; }
    __forceinline const Matrix44_tpl<float>& GetProjectionMatrixInverse() const { return m_projectionMatrixInverse; }
    __forceinline const Matrix44_tpl<float>& GetViewMatrix() const { return m_viewMatrix; }
    __forceinline const Matrix44_tpl<float>& GetViewMatrixInverse() const { return m_viewMatrixInverse; }
    __forceinline const Matrix44_tpl<float>& GetProjectionMatrix() const { return m_projectionMatrix; }
    __forceinline const Matrix44_tpl<float>& GetViewProjectionMatrix() const { return m_viewProjectionMatrix; }
    __forceinline const ndVec_tpl<float, 3>& GetFrontVector() const { return m_frontVector; }
    __forceinline const ndVec_tpl<float, 3>& GetUpVector() const { return m_upVector; }
    __forceinline const ndVec_tpl<float, 3>& GetLeftVector() const { return m_leftVector; }
    __forceinline float GetProjectionRatio() const { return m_projectionRatio; }
    __forceinline float GetFOV() const { return m_fov; }
    __forceinline float GetNearFOV() const { return m_nearFOV; }
    __forceinline float GetZMin() const { return m_nearClipDistance; }
    __forceinline ProjectionType GetProjectionType() const { return m_projType; }
    __forceinline float GetZMax() const { return m_farClipDistance; }

    // World space (after pWorldMatrix, if given) to clip space.
    ndVec_tpl<float, 4> ProjectWithoutWDivision(const ndVec_tpl<float, 3>& vPoint,
                                                const Matrix44_tpl<float>* pWorldMatrix) const;
    // The same, divided by w.
    ndVec_tpl<float, 3> Project(const ndVec_tpl<float, 3>& vPoint, const Matrix44_tpl<float>* pWorldMatrix) const;
    void GetUnProjectToWorldSpaceCache(SProjectionCache& out_projCache) const;
    // A point on the screen and its depth (0 to 1) to world space.
    void UnProject(float screenXInPixel, float screenYInPixel, float screenZNormalize, int _viewportPosX,
                   int _viewportPosY, int _viewportSizeX, int _viewportSizeY, float* px, float* py, float* pz,
                   const SProjectionCache& _projCache) const;

protected:
    // viewport: x, y, width, height. False, and nothing written, for a point at infinity.
    bool UnProject(float x, float y, float z, const SProjectionCache& _projCache, const int viewport[4], float* objx,
                   float* objy, float* objz) const;

    uint64 m_id;
    bool m_useAngles;
    ndAngle3<float> m_angles;
    float m_projectionRatio;
    float m_projectedSizeFactor;
    ProjectionType m_projType;
    Matrix44_tpl<float> m_viewMatrix;             // world to view: x right, y up, looking along -z
    Matrix44_tpl<float> m_viewMatrixInverse;
    Matrix44_tpl<float> m_viewMatrixPure;         // the camera in the world: x right, y forward, z up
    Matrix44_tpl<float> m_projectionMatrix;
    Matrix44_tpl<float> m_projectionMatrixInverse;
    Matrix44_tpl<float> m_viewProjectionMatrix;
    Matrix44_tpl<float> m_viewProjectionMatrixInverse;
    ndVec_tpl<float, 3> m_position;
    ndVec_tpl<float, 3> m_frontVector;
    ndVec_tpl<float, 3> m_upVector;
    ndVec_tpl<float, 3> m_leftVector;
    float m_nearClipDistance;
    float m_farClipDistance;
    float m_fov;      // horizontal, radians
    float m_nearFOV;  // that of the weapon and hands
    CCullingFrustum m_cullingFrustum;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CCamera, m_viewMatrix, 0x30);
        FC4_OFFSET(CCamera, m_viewProjectionMatrix, 0x170);
        FC4_OFFSET(CCamera, m_position, 0x1F0);
        FC4_OFFSET(CCamera, m_nearClipDistance, 0x220);
        FC4_OFFSET(CCamera, m_cullingFrustum, 0x230);
    }
};
FC4_SIZE(CCamera, 0x3B0);

// invertDepth: the projection has its near plane at depth 1.
void UpdateCullingFrustum(CCullingFrustum& frustum, const CCamera& camera, bool invertDepth);
