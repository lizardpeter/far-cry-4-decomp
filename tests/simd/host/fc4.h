// Only for the Linux math tests. The real fc4.h declares the Windows CRT.
#pragma once
#include <cmath>
#define __forceinline inline
#define FC4_CRT extern "C"
#define FC4_EXTERN_MEMBER static
#define __declspec(x)
#define FC4_SIZE(cls, size) static_assert(sizeof(cls) == size)
