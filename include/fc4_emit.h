// Not part of the original source.
#pragma once

// On an inline function that the original has out of line, so that it is compiled, and can be tested, though nothing in
// src/ uses it yet.
// In the enhanced DLL, which carries nothing that it doesn't replace, such a function is the original's.
#ifdef FC4_ENHANCED
#define FC4_EMIT __declspec(dllimport)
#else
#define FC4_EMIT __attribute__((used))
#endif

// The same reference, but the compiler doesn't know: for the result of a function that a test stands in for, which would
// otherwise reach the callers without the call's result being looked at.
template <class T> __forceinline T& FC4Opaque(T& value) {
    T* p = &value;
    __asm__("" : "+r"(p));
    return *p;
}
