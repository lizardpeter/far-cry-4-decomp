// code/graphicstoolbox/cullingfrustum.h (partial)
#pragma once
#include "code/core/math/vector3.h"

class CCullingFrustum {
public:
    enum EPlaneIndex {
        EPlaneIndex_Near,
        EPlaneIndex_Far,
        EPlaneIndex_Right,
        EPlaneIndex_Left,
        EPlaneIndex_Top,
        EPlaneIndex_Bottom,
        EPlaneIndex_Count,
        EPlaneIndex_Custom = EPlaneIndex_Count,
        EPlaneIndex_CountWithCustom,
    };

    CCullingFrustum();
    void SetFrustumPlaneOut(EPlaneIndex index, const Plane& plane);
    // From the eye to the corners of the near plane: left top, right top, left bottom, right bottom.
    __forceinline void SetClipCorners(const ndVec_tpl<float, 3>* corners) {
        m_cltp = corners[0];
        m_crtp = corners[1];
        m_clbp = corners[2];
        m_crbp = corners[3];
    }
    __forceinline void SetFarPlaneCorners(const ndVec_tpl<float, 3>* corners) {
        for (int i = 0; i < 4; ++i)
            m_farPlaneCorners[i] = corners[i];
    }
    void SetNearPlaneCorners(const ndVec_tpl<float, 3>* corners, bool updatePlane);
    __forceinline void SetPosition(const ndVec_tpl<float, 3>& position) { m_position = position; }

private:
    Plane m_frustumOut[EPlaneIndex_CountWithCustom];
    Plane m_frustumIn[EPlaneIndex_CountWithCustom];
    ndVec_tpl<float, 3> m_cltp, m_crtp, m_clbp, m_crbp;
    ndVec_tpl<float, 3> m_position;
    bool m_useCustomPlane;
    ndVec_tpl<float, 3> m_nearPlaneCorners[4];
    ndVec_tpl<float, 3> m_farPlaneCorners[4];
};
FC4_SIZE(CCullingFrustum, 0x180);
