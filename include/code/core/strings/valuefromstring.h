// ndStringUtils::FromString: what ToString wrote, read again. False when the text doesn't start with the value; what it
// was read into may have changed by then.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/math/color.h"
#include "code/core/math/matrix.h"

namespace ndStringUtils {
bool FromString(const char* s, ndVec_tpl<float, 4>& val);  // the last may be missing: 0
bool FromString(const char* s, ndVec_tpl<int, 4>& val);    // the same
bool FromString(const char* s, ndAngle3<float>& val);      // from degrees
bool FromString(const char* s, Matrix44_tpl<float>& val);

// The original has these in place only.
__forceinline bool FromString(const char* s, unsigned char& val) {
    unsigned int value;
    if (sscanf(s, "%u", &value) != 1)
        return false;
    val = (unsigned char)value;
    return true;
}
__forceinline bool FromString(const char* s, signed char& val) {
    int value;
    if (sscanf(s, "%i", &value) != 1)
        return false;
    val = (signed char)value;
    return true;
}
__forceinline bool FromString(const char* s, unsigned short& val) {
    unsigned int value;
    if (sscanf(s, "%u", &value) != 1)
        return false;
    val = (unsigned short)value;
    return true;
}
__forceinline bool FromString(const char* s, short& val) {
    int value;
    if (sscanf(s, "%i", &value) != 1)
        return false;
    val = (short)value;
    return true;
}
__forceinline bool FromString(const char* s, int& val) { return sscanf(s, "%i", &val) == 1; }
__forceinline bool FromString(const char* s, uint32& val) { return sscanf(s, "%lu", &val) == 1; }
__forceinline bool FromString(const char* s, uint64& val) { return sscanf(s, "%llu", &val) == 1; }
__forceinline bool FromString(const char* s, float& val) { return sscanf(s, "%g", &val) == 1; }
__forceinline bool FromString(const char* s, ndVec_tpl<float, 2>& val) {
    return sscanf(s, "%g,%g", &val.x, &val.y) == 2;
}
__forceinline bool FromString(const char* s, ndVec_tpl<float, 3>& val) {
    return sscanf(s, "%g,%g,%g", &val.x, &val.y, &val.z) == 3;
}
__forceinline bool FromString(const char* s, ndVec_tpl<int, 2>& val) {
    return sscanf(s, "%i,%i", &val.x, &val.y) == 2;
}
__forceinline bool FromString(const char* s, ndVec_tpl<int, 3>& val) {
    return sscanf(s, "%i,%i,%i", &val.x, &val.y, &val.z) == 3;
}

template <class T> bool FromString(const char* s, ndColor<T>& val) {  // line 220: from sRGB
    T color;
    if (!FromString(s, color))
        return false;
    val.SetFromSRGB(color);
    return true;
}

// Reads "Count(2) first;second;". The count only makes room: whatever follows is read, up to the last semicolon.
template <class Container, class T> bool ContainerFromString(const char* s, Container& container, const T&) {  // line 239
    container.ClearAndFree();
    if (strncmp(s, "Count", 5) != 0)
        return false;
    unsigned int count = 0;
    if (sscanf(s, "Count(%u) ", &count) != 1)
        return false;
    if (count == 0)
        return true;
    container.Reserve(count);
    const char* p = strchr(s, ')') + 1;
    do {
        p++;  // the space, or the semicolon
        T value;
        if (!FromString(p, value))
            return false;
        container.Add(value);
        p = strchr(p, ';');
    } while (p && p[1]);
    return true;
}
}  // namespace ndStringUtils
