#pragma once

namespace Simd {
// Published before the runtime installs any redirects. Tests that omit DLL startup
// can still exercise the baseline implementations.
inline bool avx2;

// Check once at startup. The freestanding DLL has no compiler CPU dispatch runtime.
inline bool HasAVX2() {
    unsigned a, b, c, d;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
    if (a < 7)
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if ((c & 0x18000000) != 0x18000000) // AVX and OSXSAVE
        return false;
    __asm__("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
    if ((a & 6) != 6) // XMM and YMM state
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
    return (b & 32) != 0;
}

} // namespace Simd
