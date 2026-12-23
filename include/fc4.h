// Build-environment helpers for the reconstruction. Not part of the original source.
#pragma once

using uint32 = unsigned long;  // the original's 32-bit type: its signatures decorate as `unsigned long` (K)
using uint64 = unsigned long long;

// A file static. The original's symbol for it is its plain name, so give ours the same one: the tests then find both.
// An array's bounds are the third argument.
#define FC4_STATIC(type, name, ...) extern type name __VA_ARGS__ __asm__(#name); type name __VA_ARGS__

// A global of the original that isn't reconstructed yet, with its original type and name: `FC4_EXTERN CFoo* g_foo;` in
// its namespace, `FC4_EXTERN_MEMBER CFoo* ms_instance;` for a static member, in its class with its original access. For a file static, whose symbol is its plain name, use
// FC4_EXTERN_STATIC(type, name). When a file under src/ defines the variable, its definition is used instead.
#define FC4_EXTERN extern __declspec(dllimport)
#define FC4_EXTERN_MEMBER static __declspec(dllimport)
#define FC4_EXTERN_STATIC(type, name, ...) extern __declspec(dllimport) type name __VA_ARGS__ __asm__(#name)

// Checks a member's offset against the original's PC code. Fine for classes with bases too, whatever the standard says.
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#define FC4_OFFSET(cls, member, offset) static_assert(__builtin_offsetof(cls, member) == offset, #cls "::" #member)
#define FC4_SIZE(cls, size) static_assert(sizeof(cls) == size, "sizeof " #cls)

// A function the game imports from its C runtime (MSVCR100.dll) and calls through its import table.
#define FC4_CRT extern "C" __declspec(dllimport)

FC4_CRT int tolower(int c);
FC4_CRT long long _time64(long long* t);
FC4_CRT char* _ui64toa(uint64 value, char* string, int radix);
extern "C" void* memcpy(void* to, const void* from, uint64 size);  // the original links a thunk
FC4_CRT void* memmove(void* to, const void* from, uint64 size);
extern "C" void* memset(void* to, int value, uint64 size);
extern "C" int memcmp(const void* a, const void* b, uint64 size);
extern "C" __forceinline uint64 strlen(const char* s) {  // this and the next two: expanded in place by the original's compiler
    const char* p = s;
    while (*p)
        p++;
    return p - s;
}
extern "C" __forceinline char* strcpy(char* to, const char* from) {
    char* p = to;
    while ((*p++ = *from++)) {
    }
    return to;
}
extern "C" __forceinline char* strcat(char* to, const char* from) {
    strcpy(to + strlen(to), from);
    return to;
}
FC4_CRT int strcmp(const char* a, const char* b);
FC4_CRT int strncmp(const char* a, const char* b, uint64 n);
FC4_CRT int _stricmp(const char* a, const char* b);
FC4_CRT int _strnicmp(const char* a, const char* b, uint64 n);
FC4_CRT const char* strchr(const char* s, int c);
FC4_CRT const char* strrchr(const char* s, int c);
FC4_CRT const char* strstr(const char* s, const char* what);
FC4_CRT int toupper(int c);
FC4_CRT int sprintf(char* out, const char* format, ...);
FC4_CRT int sscanf(const char* s, const char* format, ...);
FC4_CRT int _vsnprintf(char* out, uint64 size, const char* format, char* args);
FC4_CRT int _vsnwprintf(unsigned short* out, uint64 size, const unsigned short* format, char* args);
extern "C" int swprintf(unsigned short* out, uint64 size, const unsigned short* format, ...);  // the original's own copy
