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
}  // namespace ndStringUtils
