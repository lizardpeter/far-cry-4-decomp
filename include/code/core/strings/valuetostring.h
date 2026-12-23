// ndStringUtils::ToString: values as text.
#pragma once
#include "code/core/containers/string.h"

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
}  // namespace ndStringUtils
