// ndStringUtils::ToString: values as text.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/math/aabbox.h"
#include "code/core/math/matrix.h"

namespace ndStringUtils {
__forceinline ndString ToString(const char* val) { return ndString(val); }
ndString ToString(unsigned char val);
ndString ToString(short val);
ndString ToString(unsigned short val);
ndString ToString(int val);
ndString ToString(unsigned int val);
ndString ToString(long val);
ndString ToString(uint32 val);
ndString ToString(uint64 val);
ndString ToString(float val);  // six significant digits: not enough to read the same value back
ndString ToString(const ndVec_tpl<float, 2>& val);
ndString ToString(const ndVec_tpl<float, 3>& val);
ndString ToString(const ndVec_tpl<float, 4>& val);
ndString ToString(const ndVec_tpl<int, 4>& val);
ndString ToString(const Gear::Quaternion4<float>& val);  // w first
ndString ToString(const ndAngle3<float>& val);           // in degrees
ndString ToString(const ndAngle<float>& val);            // in degrees
ndString ToString(const CAABBox& val);
ndString ToString(const CAABBox2D& val);
ndString ToString(const Matrix44_tpl<float>& val);

// The original has these in place only.
__forceinline ndString ToString(signed char val) {
    char buffer[12];
    sprintf(buffer, "%i", val);
    return ndString(buffer);
}
__forceinline ndString ToString(const ndVec_tpl<int, 2>& val) {
    char buffer[256];
    sprintf(buffer, "%i,%i", val.x, val.y);
    return ndString(buffer);
}
__forceinline ndString ToString(const ndVec_tpl<int, 3>& val) {
    char buffer[256];
    sprintf(buffer, "%i,%i,%i", val.x, val.y, val.z);
    return ndString(buffer);
}

// "Count(2) first;second;"
template <class Container> ndString ContainerToString(const Container& container) {  // line 202
    char buffer[64];
    sprintf(buffer, "Count(%u) ", container.Size());
    ndString result(buffer);
    for (const typename Container::value_type* it = container.Begin(); it != container.End(); ++it) {
        result += ToString(*it);
        result += ";";
    }
    return result;
}
}  // namespace ndStringUtils
