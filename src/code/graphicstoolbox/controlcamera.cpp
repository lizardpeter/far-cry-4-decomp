// code/graphicstoolbox/controlcamera.cpp
#include "code/graphicstoolbox/controlcamera.h"

FC4_CRT float atanf(float x);

const float CControlCamera::s_kfDefaultZMax = 1024.0f;
const float CControlCamera::s_kfDefaultZMin = 0.25f;
const float CControlCamera::s_kfDefaultFOV = 1.5707963267948966f;

// 18016A510  controlcamera.cpp:16
CControlCamera::CControlCamera()
    : m_viewSurfaceX(1.0f), m_viewSurfaceZ(1.0f), m_userDirection(0, 1, 0), m_userUp(0, 0, 1) {
    m_zoomMatrix.SetIdentity();
    m_nearClipDistance = s_kfDefaultZMin;
    m_farClipDistance = s_kfDefaultZMax;
    m_fov = s_kfDefaultFOV;
    m_nearFOV = s_kfDefaultFOV;
    m_projectionRatio = 1.0f;
}

// 180164750  controlcamera.cpp:30
void CControlCamera::SetViewportResolution(float viewportWidth, float viewportHeight) {
    m_viewSurfaceX = viewportWidth;
    m_viewSurfaceZ = viewportHeight;
}

// 1801665C0  controlcamera.cpp:41
void CControlCamera::SetDirection(const ndVec_tpl<float, 3>& direction) {
    m_userDirection = direction;
    m_userDirection.Normalize();
}

// 180166650  controlcamera.cpp:47
void CControlCamera::SetUp(const ndVec_tpl<float, 3>& up) {
    m_userUp = up;
    m_userUp.Normalize();
}

// 18016A5D0  controlcamera.cpp:53
void CControlCamera::Update(bool invertDepth) {
    // Where the camera is and looks.
    if (m_useAngles) {
        m_viewMatrixPure.SetRotationXYZ44(m_angles, m_position);
    } else {
        // Up isn't straightened to the direction: the matrix is a rotation only if the two were at right angles.
        ndVec_tpl<float, 3> right = Cross(m_userDirection, m_userUp);
        right.Normalize();
        m_viewMatrixPure.SetIdentity();
        m_viewMatrixPure.SetRow(0, right);
        m_viewMatrixPure.SetRow(1, m_userDirection);
        m_viewMatrixPure.SetRow(2, m_userUp);
        m_viewMatrixPure.SetRow(3, m_position);
    }

    // From z up to y up: a quarter turn about x.
    const float sine = sinf(1.5707963267948966f), cosine = cosf(1.5707963267948966f);
    Matrix44_tpl<float> turn;
    turn.m[0] = Gear::Vector4<float>(1, 0, 0, 0);
    turn.m[1] = Gear::Vector4<float>(0, cosine, sine, 0);
    turn.m[2] = Gear::Vector4<float>(0, -sine, cosine, 0);
    turn.m[3] = Gear::Vector4<float>(0, 0, 0, 1);
    m_viewMatrixInverse = m_viewMatrixPure * turn;

    const ndVec_tpl<float, 3> x = m_viewMatrixInverse.GetRow(0);
    const ndVec_tpl<float, 3> y = m_viewMatrixInverse.GetRow(1);
    const ndVec_tpl<float, 3> z = m_viewMatrixInverse.GetRow(2);
    m_viewMatrix.m[0] = Gear::Vector4<float>(x.x, y.x, z.x, 0);
    m_viewMatrix.m[1] = Gear::Vector4<float>(x.y, y.y, z.y, 0);
    m_viewMatrix.m[2] = Gear::Vector4<float>(x.z, y.z, z.z, 0);
    m_viewMatrix.m[3] = Gear::Vector4<float>(-Dot(m_position, x), -Dot(m_position, y), -Dot(m_position, z), 1);

    // The lens. An inverted depth is the same projection with the clip distances exchanged.
    float nearDistance = m_nearClipDistance, farDistance = m_farClipDistance;
    if (invertDepth) {
        nearDistance = m_farClipDistance;
        farDistance = m_nearClipDistance;
    }
    if (m_projType == PROJTYPE_PERSPECTIVE) {
        float half = m_fov * 0.5f;
        float tangentX = sinf(half) / cosf(half);
        float tangentY = tangentX / m_projectionRatio;
        float fovY = atanf(tangentY) * 2.0f;
        float fovX = atanf(tangentX) * 2.0f;
        m_projectionMatrix = MatrixPerspectiveFovRH(fovX, fovY, nearDistance, farDistance);
        m_projectionMatrixInverse = MatrixInversePerspectiveFovRH(fovX, fovY, nearDistance, farDistance);
        m_projectedSizeFactor = 1.0f / (tangentX < tangentY ? tangentX : tangentY);
    } else {
        float range = nearDistance - farDistance;
        float scaleZ = 1.0f / range;
        m_projectionMatrix.m[0] = Gear::Vector4<float>(2.0f / m_viewSurfaceX, 0, 0, 0);
        m_projectionMatrix.m[1] = Gear::Vector4<float>(0, 2.0f / m_viewSurfaceZ, 0, 0);
        m_projectionMatrix.m[2] = Gear::Vector4<float>(0, 0, scaleZ, 0);
        m_projectionMatrix.m[3] = Gear::Vector4<float>(0, 0, scaleZ * nearDistance, 1);
        m_projectionMatrixInverse.m[0] = Gear::Vector4<float>(m_viewSurfaceX * 0.5f, 0, 0, 0);
        m_projectionMatrixInverse.m[1] = Gear::Vector4<float>(0, m_viewSurfaceZ * 0.5f, 0, 0);
        m_projectionMatrixInverse.m[2] = Gear::Vector4<float>(0, 0, range, 0);
        m_projectionMatrixInverse.m[3] = Gear::Vector4<float>(0, 0, -nearDistance, 1);
        m_projectedSizeFactor = 2.0f / (m_viewSurfaceX < m_viewSurfaceZ ? m_viewSurfaceX : m_viewSurfaceZ);
    }

    m_projectionMatrix = m_zoomMatrix * m_projectionMatrix;
    m_viewProjectionMatrix = m_projectionMatrix * m_viewMatrix;
    Matrix44_tpl<float> zoomInverse = m_zoomMatrix;
    zoomInverse.Invert44();
    m_projectionMatrixInverse = m_projectionMatrixInverse * zoomInverse;
    m_viewProjectionMatrixInverse = m_viewMatrixInverse * m_projectionMatrixInverse;

    m_frontVector = m_viewMatrixPure.GetRow(1);
    m_upVector = m_viewMatrixPure.GetRow(2);
    m_leftVector = -m_viewMatrixPure.GetRow(0);
    m_frontVector.Normalize();
    m_upVector.Normalize();
    m_leftVector.Normalize();
    UpdateCullingFrustum(m_cullingFrustum, *this, invertDepth);
}
