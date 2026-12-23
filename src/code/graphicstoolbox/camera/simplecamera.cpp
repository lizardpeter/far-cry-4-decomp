// code/graphicstoolbox/camera/simplecamera.cpp
#include "code/graphicstoolbox/camera/simplecamera.h"
#include "code/core/math/matrix.h"

static const float kDefaultFOV = 1.5707963267948966f;

// 18012CA50  simplecamera.cpp:27
CSimpleCamera::CSimpleCamera()
    : m_projectionType(EProjectionType_Perspective), m_nearDistance(0.25f), m_farDistance(100.0f),
      m_overrideFOV(false), m_orthoWidth(1.0f), m_orthoHeight(1.0f), m_keepOrthoHeight(true), m_useAngles(true),
      m_position(0, 0, 0), m_positionFractions(0, 0, 0), m_frontVector(0, 1, 0), m_upVector(0, 0, 1),
      m_rightVector(1, 0, 0), m_angles(0, 0, 0) {
    m_currentFOV.x = m_currentFOV.y = kDefaultFOV;
    m_currentNearFOV.x = m_currentNearFOV.y = kDefaultFOV;
    m_typicalFOV.x = m_typicalFOV.y = kDefaultFOV;
    m_currentFOVOverride.x = m_currentFOVOverride.y = kDefaultFOV;
    m_currentNearFOVOverride.x = m_currentNearFOVOverride.y = kDefaultFOV;
    m_typicalFOVOverride.x = m_typicalFOVOverride.y = kDefaultFOV;
}

// 1801268F0  simplecamera.cpp:59
void CSimpleCamera::SetAngles(const ndAngle3<float>& angles) {
    m_useAngles = true;
    m_angles = angles;
    Matrix44_tpl<float> rotation;
    rotation.SetRotationXYZ44(angles, ndVec_tpl<float, 3>(0, 0, 0));
    m_rightVector = rotation.GetRow(0);
    m_frontVector = rotation.GetRow(1);
    m_upVector = rotation.GetRow(2);
}

// 180125690  simplecamera.cpp:72
void CSimpleCamera::SetFOV(float horizontalFOV, EFOVType fovType) {
    switch (fovType) {
    case EFOV_Current:
        m_currentFOV.x = m_currentFOV.y = horizontalFOV;
        break;
    case EFOV_Near:
        m_currentNearFOV.x = m_currentNearFOV.y = horizontalFOV;
        break;
    case EFOV_Typical:
        m_typicalFOV.x = m_typicalFOV.y = horizontalFOV;
        break;
    default:
        m_typicalFOV.x = m_typicalFOV.y = horizontalFOV;
        m_currentNearFOV.x = m_currentNearFOV.y = horizontalFOV;
        m_currentFOV.x = m_currentFOV.y = horizontalFOV;
        break;
    }
}

// 1801256D0  simplecamera.cpp:99
void CSimpleCamera::SetFOV(const ndVec_tpl<float, 2>& fov, EFOVType fovType) {
    switch (fovType) {
    case EFOV_Current:
        m_currentFOV = fov;
        break;
    case EFOV_Near:
        m_currentNearFOV = fov;
        break;
    case EFOV_Typical:
        m_typicalFOV = fov;
        break;
    default:
        m_currentFOV = fov;
        m_currentNearFOV = fov;
        m_typicalFOV = fov;
        break;
    }
}

// 18011EFF0  simplecamera.cpp:120
void CSimpleCamera::EnableFOVOverride(bool enable) { m_overrideFOV = enable; }

// 180125720  simplecamera.cpp:125
void CSimpleCamera::SetFOVOverride(const ndVec_tpl<float, 2>& fov, EFOVType fovType) {
    switch (fovType) {
    case EFOV_Current:
        m_currentFOVOverride = fov;
        break;
    case EFOV_Near:
        m_currentNearFOVOverride = fov;
        break;
    case EFOV_Typical:
        m_typicalFOVOverride = fov;
        break;
    default:
        m_currentFOVOverride = fov;
        m_currentNearFOVOverride = fov;
        m_typicalFOVOverride = fov;
        break;
    }
}

// 18011F000  simplecamera.cpp:146
const ndVec_tpl<float, 2>& CSimpleCamera::GetFOV(EFOVType fovType) const {
    switch (fovType) {
    case EFOV_Near:
        return m_overrideFOV ? m_currentNearFOVOverride : m_currentNearFOV;
    case EFOV_Typical:
        return m_overrideFOV ? m_typicalFOVOverride : m_typicalFOV;
    default:
        return m_overrideFOV ? m_currentFOVOverride : m_currentFOV;
    }
}
