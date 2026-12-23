#include "code/core/basic/crc.h"
#include "runtime/enhanced.h"

// P0002 (B0001): lengths of 2 GB and more, which the original counts down as negative numbers and skips. The chaining
// forms take the whole length, so these are written on top of them.

// 180001090
uint32 CreateCRC(const char* rawData, uint32 len) { return AppendToCRC(0, rawData, len); }

// 1800010D0
uint32 CreateCRCNoCase(const char* rawData, uint32 len) {
    uint32 crc = 0;
    while (len--) {
        char lower = (char)tolower((unsigned char)*rawData++);
        crc = AppendToCRC(crc, &lower, 1);
    }
    return crc;
}

// 180001230
uint64 CreateCRC64(const char* rawData, uint32 len) { return AppendToCRC64(0, rawData, len); }
