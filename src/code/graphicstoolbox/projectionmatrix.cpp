// code/graphicstoolbox/projectionmatrix.cpp (partial)
#include "code/graphicstoolbox/controlcamera.h"

// 1801648C0  projectionmatrix.cpp:13
void GetHalfFovTanXY(float fovX, float aspectRatio, float& tanX, float& tanY) {
    float half = fovX * 0.5f;
    tanX = sinf(half) / cosf(half);
    tanY = tanX / aspectRatio;
}

// 1801656D0  projectionmatrix.cpp:27
Matrix44_tpl<float> MatrixPerspectiveFovRH(float fFOVX, float fFOVY, float fNear, float fFar) {
    float w = 1.0f / (sinf(fFOVX * 0.5f) / cosf(fFOVX * 0.5f));
    float h = 1.0f / (sinf(fFOVY * 0.5f) / cosf(fFOVY * 0.5f));
    float range = fNear - fFar;
    Matrix44_tpl<float> matrix;
    matrix.m[0] = Gear::Vector4<float>(w, 0, 0, 0);
    matrix.m[1] = Gear::Vector4<float>(0, h, 0, 0);
    matrix.m[2] = Gear::Vector4<float>(0, 0, fFar / range, -1);
    matrix.m[3] = Gear::Vector4<float>(0, 0, fNear * fFar / range, 0);
    return matrix;
}

// 180165800  projectionmatrix.cpp:186
Matrix44_tpl<float> MatrixInversePerspectiveFovRH(float fFOVX, float fFOVY, float fNear, float fFar) {
    float w = sinf(fFOVX * 0.5f) / cosf(fFOVX * 0.5f);
    float h = sinf(fFOVY * 0.5f) / cosf(fFOVY * 0.5f);
    Matrix44_tpl<float> matrix;
    matrix.m[0] = Gear::Vector4<float>(w, 0, 0, 0);
    matrix.m[1] = Gear::Vector4<float>(0, h, 0, 0);
    matrix.m[2] = Gear::Vector4<float>(0, 0, 0, (fNear - fFar) / (fNear * fFar));
    matrix.m[3] = Gear::Vector4<float>(0, 0, -1, 1.0f / fNear);
    return matrix;
}

// 18016AF80  projectionmatrix.cpp:288
Matrix44_tpl<float> MatrixScreenZoom(const ndVec_tpl<int, 2>& min, const ndVec_tpl<int, 2>& max,
                                     const ndVec_tpl<int, 2>& size) {
    Matrix44_tpl<float> matrix;
    matrix.SetIdentity();
    if (min.x == 0 && min.y == 0 && max.x == size.x && max.y == size.y)
        return matrix;
    float width = static_cast<float>(size.x), height = static_cast<float>(size.y);
    float scaleX = width / static_cast<float>(max.x - min.x);
    float scaleY = height / static_cast<float>(max.y - min.y);
    float left = static_cast<float>(min.x) / width * 2.0f - 1.0f;
    float top = 1.0f - static_cast<float>(min.y) / height * 2.0f;
    matrix.m[0] = Gear::Vector4<float>(scaleX, 0, 0, 0);
    matrix.m[1] = Gear::Vector4<float>(0, scaleY, 0, 0);
    matrix.m[2] = Gear::Vector4<float>(0, 0, 1, 0);
    matrix.m[3] = Gear::Vector4<float>(-1.0f - left * scaleX, 1.0f - top * scaleY, 0, 1);
    return matrix;
}
