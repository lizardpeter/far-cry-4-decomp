#include "code/core/containers/stringutils.h"

namespace ndStringUtils {
constexpr int SIZE = 0x1000;

// P0122 (B0051). 180012240 and 1800101B0
// _vsnprintf ends the text only if there is room for that. A text that is too long is cut; the original read on behind the
// buffer.
const ndString printf(const char* fmt, ...) {
    char buffer[SIZE];
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, fmt);
    _vsnprintf(buffer, SIZE, fmt, args);
    __builtin_ms_va_end(args);
    buffer[SIZE - 1] = 0;
    return ndString(buffer);
}

const ndWString printf(const unsigned short* fmt, ...) {
    unsigned short buffer[SIZE];
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, fmt);
    _vsnwprintf(buffer, SIZE, fmt, args);
    __builtin_ms_va_end(args);
    buffer[SIZE - 1] = 0;
    return ndWString(buffer);
}
}  // namespace ndStringUtils
