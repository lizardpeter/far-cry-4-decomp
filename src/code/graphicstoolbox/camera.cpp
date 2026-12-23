// code/graphicstoolbox/camera.cpp
#include "code/graphicstoolbox/camera.h"
#include "external/gear/math/matrix44.h"

// 180169920  camera.cpp:21
CCamera::CCamera()
    : m_id(0), m_useAngles(true), m_angles(ndAngle3<float>::Angle3Zero), m_projectionRatio(1.0f),
      m_projectedSizeFactor(1.0f), m_projType(PROJTYPE_PERSPECTIVE), m_position(0, 0, 0), m_frontVector(1, 0, 0),
      m_upVector(0, 0, 1), m_leftVector(0, -1, 0), m_nearClipDistance(0.0f), m_farClipDistance(0.0f),
      m_fov(0.78539816339744831f) {
    // m_nearFOV and the matrices are left as they are.
}

// 180168FF0  camera.cpp:33
ndVec_tpl<float, 4> CCamera::ProjectWithoutWDivision(const ndVec_tpl<float, 3>& vPoint,
                                                     const Matrix44_tpl<float>* pWorldMatrix) const {
    const Matrix44_tpl<float>* pMatrixFinal = &m_viewProjectionMatrix;
    Matrix44_tpl<float> matrix;
    if (pWorldMatrix) {
        matrix = m_viewProjectionMatrix * *pWorldMatrix;
        pMatrixFinal = &matrix;
    }
    return pMatrixFinal->TransformPointHomogenous4(vPoint);
}

// 180169070  camera.cpp:47
ndVec_tpl<float, 3> CCamera::Project(const ndVec_tpl<float, 3>& vPoint, const Matrix44_tpl<float>* pWorldMatrix) const {
    ndVec_tpl<float, 4> vScreen = ProjectWithoutWDivision(vPoint, pWorldMatrix);
    float invW = vScreen.w != 0.0f ? 1.0f / vScreen.w : 100000.0f;
    ndVec_tpl<float, 3> result(vScreen.x * invW, vScreen.y * invW, vScreen.z * invW);
    if (vScreen.z < 0.0f)
        result.z = -result.z;
    return result;
}

// 180169220  camera.cpp:106
void CCamera::GetUnProjectToWorldSpaceCache(SProjectionCache& out_projCache) const {
    Matrix44_tpl<float> matrix = m_projectionMatrix * m_viewMatrix;
    Gear::InvertMatrix44(&matrix.m[0].x, out_projCache.inverseMatrix);
}

// 180166540  camera.cpp:125
void CCamera::UnProject(float screenXInPixel, float screenYInPixel, float screenZNormalize, int _viewportPosX,
                        int _viewportPosY, int _viewportSizeX, int _viewportSizeY, float* px, float* py, float* pz,
                        const SProjectionCache& _projCache) const {
    int viewport[4] = {_viewportPosX, _viewportPosY, _viewportSizeX, _viewportSizeY};
    UnProject(screenXInPixel, screenYInPixel, screenZNormalize, _projCache, viewport, px, py, pz);
}

// 180165360  camera.cpp:154
bool CCamera::UnProject(float x, float y, float z, const SProjectionCache& _projCache, const int viewport[4],
                        float* objx, float* objy, float* objz) const {
    const float* m = _projCache.inverseMatrix;
    float inX = (x - float(viewport[0])) / float(viewport[2]) * 2.0f - 1.0f;
    float inY = (1.0f - (y - float(viewport[1])) / float(viewport[3])) * 2.0f - 1.0f;
    float outX = inX * m[0] + inY * m[4] + z * m[8] + m[12];
    float outY = inX * m[1] + inY * m[5] + z * m[9] + m[13];
    float outZ = inX * m[2] + inY * m[6] + z * m[10] + m[14];
    float outW = inX * m[3] + inY * m[7] + z * m[11] + m[15];
    if (outW == 0.0f)
        return false;
    float invW = 1.0f / outW;
    *objx = invW * outX;
    *objy = invW * outY;
    *objz = invW * outZ;
    return true;
}

// The left top corner of the view at a depth of the projection: x right, y forward, z up.
static inline ndVec_tpl<float, 3> GetLeftTopCorner(const CCamera& camera, float depth) {
    ndVec_tpl<float, 4> corner =
        camera.GetProjectionMatrixInverse().TransformPointHomogenous4(ndVec_tpl<float, 3>(-1.0f, 1.0f, depth));
    float invW = 1.0f / corner.w;
    return ndVec_tpl<float, 3>(corner.x * invW, -(corner.z * invW), corner.y * invW);
}

// 1801699C0  camera.cpp:184
void UpdateCullingFrustum(CCullingFrustum& frustum, const CCamera& camera, bool invertDepth) {
    frustum.SetPosition(camera.GetPosition());

    const ndVec_tpl<float, 3> nearCorner = GetLeftTopCorner(camera, invertDepth ? 1.0f : 0.0f);
    const ndVec_tpl<float, 3> farCorner = GetLeftTopCorner(camera, invertDepth ? 0.0f : 1.0f);

    enum { LEFT_TOP, RIGHT_TOP, LEFT_BOTTOM, RIGHT_BOTTOM };
    const Matrix44_tpl<float>& world = camera.GetViewMatrixPure();
    ndVec_tpl<float, 3> clipCorners[4], nearCorners[4], farCorners[4];
    for (int i = 0; i < 4; ++i) {
        ndVec_tpl<float, 3> n(i & 1 ? -nearCorner.x : nearCorner.x, nearCorner.y, i & 2 ? -nearCorner.z : nearCorner.z);
        ndVec_tpl<float, 3> f(i & 1 ? -farCorner.x : farCorner.x, farCorner.y, i & 2 ? -farCorner.z : farCorner.z);
        clipCorners[i] = world.TransformVector(n);
        nearCorners[i] = world.TransformPoint(n);
        farCorners[i] = world.TransformPoint(f);
    }
    frustum.SetClipCorners(clipCorners);

    Plane nearPlane, right, left, top, bottom;
    if (camera.GetProjectionType() == CCamera::PROJTYPE_PERSPECTIVE) {
        const ndVec_tpl<float, 3> eye = camera.GetPosition();
        nearPlane = GetPlane(nearCorners[LEFT_TOP], nearCorners[RIGHT_TOP], nearCorners[RIGHT_BOTTOM]);
        right = GetPlane(farCorners[RIGHT_TOP], farCorners[RIGHT_BOTTOM], eye);
        left = GetPlane(farCorners[LEFT_BOTTOM], farCorners[LEFT_TOP], eye);
        top = GetPlane(farCorners[LEFT_TOP], farCorners[RIGHT_TOP], eye);
        bottom = GetPlane(farCorners[RIGHT_BOTTOM], farCorners[LEFT_BOTTOM], eye);
    } else {
        nearPlane = GetPlane(nearCorners[LEFT_TOP], nearCorners[RIGHT_TOP], nearCorners[RIGHT_BOTTOM]);
        right = GetPlane(farCorners[RIGHT_TOP], farCorners[RIGHT_BOTTOM], nearCorners[RIGHT_BOTTOM]);
        left = GetPlane(farCorners[LEFT_BOTTOM], farCorners[LEFT_TOP], nearCorners[LEFT_TOP]);
        top = GetPlane(farCorners[LEFT_TOP], farCorners[RIGHT_TOP], nearCorners[RIGHT_TOP]);
        bottom = GetPlane(farCorners[RIGHT_BOTTOM], farCorners[LEFT_BOTTOM], nearCorners[LEFT_BOTTOM]);
    }
    Plane farPlane = GetPlane(farCorners[RIGHT_BOTTOM], farCorners[RIGHT_TOP], farCorners[LEFT_TOP]);

    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Near, nearPlane);
    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Right, right);
    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Left, left);
    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Top, top);
    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Bottom, bottom);
    frustum.SetFrustumPlaneOut(CCullingFrustum::EPlaneIndex_Far, farPlane);
    frustum.SetFarPlaneCorners(farCorners);
    frustum.SetNearPlaneCorners(nearCorners, false);
}
