// Build-environment helpers for the reconstruction. Not part of the original source.
#pragma once

using uint32 = unsigned long;  // the original's 32-bit type: its signatures decorate as `unsigned long` (K)
using uint64 = unsigned long long;

// A file static. The original's symbol for it is its plain name, so give ours the same one: the tests then find both.
// An array's bounds are the third argument.
#define FC4_STATIC(type, name, ...) extern type name __VA_ARGS__ __asm__(#name); type name __VA_ARGS__

// A global of the original that isn't reconstructed yet: `FC4_EXTERN CMemMng* g_mem;` (declare it with its original type
// and name, inside its class or namespace if it has one). For a file static, whose symbol is its plain name, use
// FC4_EXTERN_STATIC(type, name). When a file under src/ defines the variable, its definition is used instead.
#define FC4_EXTERN extern __declspec(dllimport)
#define FC4_EXTERN_STATIC(type, name, ...) extern __declspec(dllimport) type name __VA_ARGS__ __asm__(#name)

// Checks a member's offset against the original's PC code.
#define FC4_OFFSET(cls, member, offset) static_assert(__builtin_offsetof(cls, member) == offset, #cls "::" #member)
#define FC4_SIZE(cls, size) static_assert(sizeof(cls) == size, "sizeof " #cls)

// A function the game imports from its C runtime (MSVCR100.dll) and calls through its import table.
#define FC4_CRT extern "C" __declspec(dllimport)

FC4_CRT int tolower(int c);
FC4_CRT long long _time64(long long* t);
