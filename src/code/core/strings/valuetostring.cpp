// The inline functions of code/core/strings/valuetostring.h.
#include "code/core/strings/valuetostring.h"

namespace ndStringUtils {
// 180041460  code/core/strings/valuetostring.h:40
ndString ToString(unsigned char val) {
    char buffer[12];
    sprintf(buffer, "%u", val);
    return ndString(buffer);
}

// 180041500  code/core/strings/valuetostring.h:46
ndString ToString(short val) {
    char buffer[12];
    sprintf(buffer, "%i", val);
    return ndString(buffer);
}

// 1800415A0  code/core/strings/valuetostring.h:52
ndString ToString(unsigned short val) {
    char buffer[12];
    sprintf(buffer, "%u", val);
    return ndString(buffer);
}

// 180041640  code/core/strings/valuetostring.h:58
ndString ToString(int val) {
    char buffer[16];
    sprintf(buffer, "%i", val);
    return ndString(buffer);
}

// 1800416E0  code/core/strings/valuetostring.h:64
ndString ToString(unsigned int val) {
    char buffer[16];
    sprintf(buffer, "%u", val);
    return ndString(buffer);
}

// 180041780  code/core/strings/valuetostring.h:70
ndString ToString(long val) {
    char buffer[16];
    sprintf(buffer, "%li", val);
    return ndString(buffer);
}

// 180012030  code/core/strings/valuetostring.h:76
ndString ToString(uint32 val) {
    char buffer[16];
    sprintf(buffer, "%lu", val);
    return ndString(buffer);
}

// 1800120D0  code/core/strings/valuetostring.h:88
ndString ToString(uint64 val) {
    char buffer[32];
    sprintf(buffer, "%llu", val);
    return ndString(buffer);
}

// 180041820  code/core/strings/valuetostring.h:94
ndString ToString(float val) {
    char buffer[32];
    sprintf(buffer, "%g", val);
    return ndString(buffer);
}

// 1800418C0  code/core/strings/valuetostring.h:116
ndString ToString(const ndVec_tpl<float, 2>& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g", val.x, val.y);
    return ndString(buffer);
}

// 180041970  code/core/strings/valuetostring.h:128
ndString ToString(const ndVec_tpl<float, 3>& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g,%g", val.x, val.y, val.z);
    return ndString(buffer);
}

// 180041A30
ndString ToString(const ndVec_tpl<float, 4>& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g,%g,%g", val.x, val.y, val.z, val.w);
    return ndString(buffer);
}

// 180041B20  code/core/strings/valuetostring.h:146
ndString ToString(const ndVec_tpl<int, 4>& val) {
    char buffer[256];
    sprintf(buffer, "%i,%i,%i,%i", val.x, val.y, val.z, val.w);
    return ndString(buffer);
}

// 180041BD0
ndString ToString(const Gear::Quaternion4<float>& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g,%g,%g", val.w, val.x, val.y, val.z);
    return ndString(buffer);
}

// 180041CC0  code/core/strings/valuetostring.h:158
ndString ToString(const ndAngle3<float>& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g,%g", val[0].GetDegrees(), val[1].GetDegrees(), val[2].GetDegrees());
    return ndString(buffer);
}

// 180041DA0  code/core/strings/valuetostring.h:164
ndString ToString(const ndAngle<float>& val) {
    char buffer[256];
    sprintf(buffer, "%g", val.GetDegrees());
    return ndString(buffer);
}

// 180041E50  code/core/strings/valuetostring.h:170
ndString ToString(const CAABBox& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g,%g;%g,%g,%g", val.m_min.x, val.m_min.y, val.m_min.z, val.m_max.x, val.m_max.y, val.m_max.z);
    return ndString(buffer);
}

// 180041F40  code/core/strings/valuetostring.h:178
ndString ToString(const CAABBox2D& val) {
    char buffer[256];
    sprintf(buffer, "%g,%g;%g,%g", val.m_min.x, val.m_min.y, val.m_max.x, val.m_max.y);
    return ndString(buffer);
}

// 180042010  code/core/strings/valuetostring.h:186
ndString ToString(const Matrix44_tpl<float>& val) {
    char buffer[512];
    const Gear::Vector4<float>* m = val.m;
    sprintf(buffer, "%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g", m[0].x, m[0].y, m[0].z, m[0].w, m[1].x, m[1].y,
            m[1].z, m[1].w, m[2].x, m[2].y, m[2].z, m[2].w, m[3].x, m[3].y, m[3].z, m[3].w);
    return ndString(buffer);
}

template ndString ContainerToString(const ndVector<unsigned short>&);        // 180046140
template ndString ContainerToString(const ndVector<short>&);                 // 180046500
template ndString ContainerToString(const ndVector<int>&);                   // 1800468C0
template ndString ContainerToString(const ndVector<uint32>&);                // 180046C70
template ndString ContainerToString(const ndVector<uint64>&);                // 180047020
template ndString ContainerToString(const ndVector<float>&);                 // 1800473E0
template ndString ContainerToString(const ndVector<ndVec_tpl<float, 2>>&);   // 1800477B0
template ndString ContainerToString(const ndVector<ndVec_tpl<int, 2>>&);     // 180047B90
template ndString ContainerToString(const ndVector<ndVec_tpl<float, 3>>&);   // 180047F50
template ndString ContainerToString(const ndVector<ndVec_tpl<int, 3>>&);     // 180048340
template ndString ContainerToString(const ndVector<unsigned char>&);         // 180048710
template ndString ContainerToString(const ndVector<signed char>&);           // 180048AD0
}  // namespace ndStringUtils
