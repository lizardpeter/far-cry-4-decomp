// Build-environment helpers for the reconstruction. Not part of the original source.
#pragma once

using uint32 = unsigned long;  // the original's 32-bit type: its signatures decorate as `unsigned long` (K)
using uint64 = unsigned long long;

// A file static. The original's symbol for it is its plain name, so give ours the same one: the tests then find both.
// An array's bounds are the third argument.
#define FC4_STATIC(type, name, ...) extern type name __VA_ARGS__ __asm__(#name); type name __VA_ARGS__

// A function the game imports from its C runtime (MSVCR100.dll) and calls through its import table.
#define FC4_CRT extern "C" __declspec(dllimport)

FC4_CRT int tolower(int c);
FC4_CRT long long _time64(long long* t);
