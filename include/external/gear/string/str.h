// Gear::Str: character and C string helpers (the original's gear/string/str.h and str.inl; partial).
#pragma once
#include "fc4.h"

FC4_CRT unsigned short towlower(unsigned short c);
FC4_CRT unsigned short towupper(unsigned short c);

namespace Gear {
namespace Str {
namespace Private {
FC4_EXTERN unsigned char g_lowerCaseMap[];
FC4_EXTERN unsigned char g_upperCaseMap[];
}  // namespace Private

__forceinline char ToLower(char c) { return Private::g_lowerCaseMap[(unsigned char)c]; }
__forceinline char ToUpper(char c) { return Private::g_upperCaseMap[(unsigned char)c]; }
__forceinline unsigned short ToLower(unsigned short c) { return towlower(c); }
__forceinline unsigned short ToUpper(unsigned short c) { return towupper(c); }

// The original tests four characters at a time.
template <class CharType> uint32 StringLength(const CharType* s) {
    const CharType* p = s;
    while (*p)
        p++;
    return (uint32)(p - s);
}

// At most `count` characters of two strings, for equality and order.
template <class CharType> __forceinline long StringComparator(const CharType* s1, const CharType* s2, uint32 count) {
    long result = 0;
    while (result == 0 && count && (*s1 || *s2)) {
        result = *s1 < *s2 ? -1 : *s2 < *s1;
        s1++;
        s2++;
        count--;
    }
    return result;
}
}  // namespace Str
}  // namespace Gear
