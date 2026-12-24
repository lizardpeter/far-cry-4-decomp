// The functions of code/core/strings/valuefromstring.h.
#include "code/core/strings/valuefromstring.h"

namespace ndStringUtils {
// 1800319E0
bool FromString(const char* s, ndVec_tpl<float, 4>& val) {
    if (sscanf(s, "%g,%g,%g,%g", &val.x, &val.y, &val.z, &val.w) == 4)
        return true;
    if (sscanf(s, "%g,%g,%g", &val.x, &val.y, &val.z) != 3)
        return false;
    val.w = 0;
    return true;
}

// 1800322F0  code/core/strings/valuefromstring.h:157
bool FromString(const char* s, ndVec_tpl<int, 4>& val) {
    if (sscanf(s, "%i,%i,%i,%i", &val.x, &val.y, &val.z, &val.w) == 4)
        return true;
    if (sscanf(s, "%i,%i,%i", &val.x, &val.y, &val.z) != 3)
        return false;
    val.w = 0;
    return true;
}

// 180031F80  code/core/strings/valuefromstring.h:177
bool FromString(const char* s, ndAngle3<float>& val) {
    float x, y, z;
    if (sscanf(s, "%g,%g,%g", &x, &y, &z) != 3)
        return false;
    val[0].SetDegrees(x);
    val[1].SetDegrees(y);
    val[2].SetDegrees(z);
    return true;
}

// 180032000  code/core/strings/valuefromstring.h:211
bool FromString(const char* s, Matrix44_tpl<float>& val) {
    Gear::Vector4<float>* m = val.m;
    return sscanf(s, "%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g", &m[0].x, &m[0].y, &m[0].z, &m[0].w, &m[1].x,
                  &m[1].y, &m[1].z, &m[1].w, &m[2].x, &m[2].y, &m[2].z, &m[2].w, &m[3].x, &m[3].y, &m[3].z, &m[3].w) == 16;
}

template bool FromString(const char*, ndColor<ndVec_tpl<float, 3>>&);  // 1800C5040
template bool FromString(const char*, ndColor<ndVec_tpl<float, 4>>&);  // 1800C29C0

template bool ContainerFromString(const char*, ndVector<unsigned char>&, const unsigned char&);                // 180032930
template bool ContainerFromString(const char*, ndVector<signed char>&, const signed char&);                    // 180032A20
template bool ContainerFromString(const char*, ndVector<unsigned short>&, const unsigned short&);              // 180032B10
template bool ContainerFromString(const char*, ndVector<short>&, const short&);                                // 180032C10
template bool ContainerFromString(const char*, ndVector<int>&, const int&);                                    // 180032D10
template bool ContainerFromString(const char*, ndVector<uint32>&, const uint32&);                              // 180032E40
template bool ContainerFromString(const char*, ndVector<uint64>&, const uint64&);                              // 180032F70
template bool ContainerFromString(const char*, ndVector<float>&, const float&);                                // 1800330A0
template bool ContainerFromString(const char*, ndVector<ndVec_tpl<float, 3>>&, const ndVec_tpl<float, 3>&);    // 1800331D0
template bool ContainerFromString(const char*, ndVector<ndVec_tpl<float, 2>>&, const ndVec_tpl<float, 2>&);    // 180033410
template bool ContainerFromString(const char*, ndVector<ndVec_tpl<int, 2>>&, const ndVec_tpl<int, 2>&);        // 180033540
template bool ContainerFromString(const char*, ndVector<ndVec_tpl<int, 3>>&, const ndVec_tpl<int, 3>&);        // 180033670
}  // namespace ndStringUtils
