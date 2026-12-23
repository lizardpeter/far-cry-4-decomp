// code/graphicstoolbox/camera/simplecamera.h (partial): the camera as the game sets it, without matrices.
#pragma once
#include "code/core/math/angle3.h"

class CSimpleCamera {
public:
    enum EProjectionType { EProjectionType_Perspective, EProjectionType_Orthogonal };
    // Current: what is drawn. Near: the weapon and hands. Typical: without zoom, for what must not change with it.
    enum EFOVType { EFOV_Current, EFOV_Near, EFOV_Typical, EFOV_All };

    CSimpleCamera();

    void SetAngles(const ndAngle3<float>& angles);
    // Radians. One value for both directions, or x (horizontal) and y.
    void SetFOV(float horizontalFOV, EFOVType fovType);
    void SetFOV(const ndVec_tpl<float, 2>& fov, EFOVType fovType);
    void EnableFOVOverride(bool enable);
    void SetFOVOverride(const ndVec_tpl<float, 2>& fov, EFOVType fovType);
    const ndVec_tpl<float, 2>& GetFOV(EFOVType fovType) const;

    EProjectionType m_projectionType;
    float m_nearDistance;
    float m_farDistance;
    ndVec_tpl<float, 2> m_currentFOV;
    ndVec_tpl<float, 2> m_currentNearFOV;
    ndVec_tpl<float, 2> m_typicalFOV;
    bool m_overrideFOV;
    ndVec_tpl<float, 2> m_currentFOVOverride;
    ndVec_tpl<float, 2> m_currentNearFOVOverride;
    ndVec_tpl<float, 2> m_typicalFOVOverride;
    float m_orthoWidth;
    float m_orthoHeight;
    bool m_keepOrthoHeight;
    bool m_useAngles;
    ndVec_tpl<float, 3> m_position;
    ndVec_tpl<float, 3> m_positionFractions;  // what m_position lost to rounding, far from the origin
    ndVec_tpl<float, 3> m_frontVector;
    ndVec_tpl<float, 3> m_upVector;
    ndVec_tpl<float, 3> m_rightVector;
    ndAngle3<float> m_angles;
};
FC4_SIZE(CSimpleCamera, 0x94);
FC4_OFFSET(CSimpleCamera, m_position, 0x4C);
