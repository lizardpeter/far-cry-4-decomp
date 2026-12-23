// ndStringUtils::ToWString: values as wide text.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/stringutils.h"

namespace ndStringUtils {
__forceinline ndWString ToWString(const unsigned short* val) { return ndWString(val); }
__forceinline ndWString ToWString(const ndWString& val) { return ndWString(val); }
__forceinline ndWString ToWString(const ndString& val) {
    ndWString result;
    Char2Wide(result, val);
    return result;
}
__forceinline ndWString ToWString(unsigned short val) {
    unsigned short buffer[7];
    swprintf(buffer, 7, (const unsigned short*)L"%u", val);
    return ndWString(buffer);
}
ndWString ToWString(unsigned char val);
ndWString ToWString(short val);
ndWString ToWString(int val);
ndWString ToWString(unsigned int val);
ndWString ToWString(long val);
ndWString ToWString(uint32 val);
ndWString ToWString(long long val);
ndWString ToWString(uint64 val);
ndWString ToWString(float val);
}  // namespace ndStringUtils
