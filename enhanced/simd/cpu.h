#pragma once

namespace Simd {
// Only native differential tests can switch implementations. Neither DLL
// contains a writable capability flag or dispatches on CPU features.
#if defined(FC4_SIMD_COMPARE)
#ifdef FC4_ENHANCED
#error Native SIMD comparison mode cannot be linked into the enhanced DLL
#endif
inline bool wide;
#elif defined(FC4_SIMD_EMULATOR)
inline constexpr bool wide = false;
#else
inline constexpr bool wide = true;
#endif

// Check once at startup. The freestanding DLL has no compiler CPU dispatch runtime.
inline bool HasAVX2() {
    unsigned a, b, c, d;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
    if (a < 7)
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if ((c & 0x18000000) != 0x18000000) // AVX and OSXSAVE
        return false;
    __asm__ volatile("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
    if ((a & 6) != 6) // XMM and YMM state
        return false;
    __asm__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
    return (b & 32) != 0;
}

} // namespace Simd
