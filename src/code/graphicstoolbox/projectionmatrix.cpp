// code/graphicstoolbox/projectionmatrix.cpp (partial)
#include "code/graphicstoolbox/controlcamera.h"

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
