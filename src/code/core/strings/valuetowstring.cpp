// The inline functions of code/core/strings/valuetowstring.h.
#include "code/core/strings/valuetowstring.h"

namespace ndStringUtils {
// 180F4B290  code/core/strings/valuetowstring.h:39
ndWString ToWString(unsigned char val) {
    unsigned short buffer[5];
    swprintf(buffer, 5, (const unsigned short*)L"%u", val);
    return ndWString(buffer);
}

// 18072F520  code/core/strings/valuetowstring.h:45
ndWString ToWString(short val) {
    unsigned short buffer[7];
    swprintf(buffer, 7, (const unsigned short*)L"%i", val);
    return ndWString(buffer);
}

// 180C69C80  code/core/strings/valuetowstring.h:57
ndWString ToWString(int val) {
    unsigned short buffer[12];
    swprintf(buffer, 12, (const unsigned short*)L"%i", val);
    return ndWString(buffer);
}

// 1807475E0  code/core/strings/valuetowstring.h:63
ndWString ToWString(unsigned int val) {
    unsigned short buffer[12];
    swprintf(buffer, 12, (const unsigned short*)L"%u", val);
    return ndWString(buffer);
}

// 180A6FE70  code/core/strings/valuetowstring.h:69
ndWString ToWString(long val) {
    unsigned short buffer[12];
    swprintf(buffer, 12, (const unsigned short*)L"%li", val);
    return ndWString(buffer);
}

// 1809BDCF0  code/core/strings/valuetowstring.h:75
ndWString ToWString(uint32 val) {
    unsigned short buffer[12];
    swprintf(buffer, 12, (const unsigned short*)L"%lu", val);
    return ndWString(buffer);
}

// 180F4B300  code/core/strings/valuetowstring.h:81
ndWString ToWString(long long val) {
    unsigned short buffer[23];
    swprintf(buffer, 23, (const unsigned short*)L"%lli", val);
    return ndWString(buffer);
}

// 18072F590  code/core/strings/valuetowstring.h:87
ndWString ToWString(uint64 val) {
    unsigned short buffer[23];
    swprintf(buffer, 23, (const unsigned short*)L"%llu", val);
    return ndWString(buffer);
}

// 18072F600  code/core/strings/valuetowstring.h:93
ndWString ToWString(float val) {
    unsigned short buffer[32];
    swprintf(buffer, 32, (const unsigned short*)L"%g", val);
    return ndWString(buffer);
}
}  // namespace ndStringUtils
