// The C runtime as the original uses it (MSVCR100.dll, through its import table), for the open-source libraries under
// src/external only: the game's own code has include/fc4.h.
#pragma once
#include <stddef.h>
#ifdef __cplusplus
#define CRT_C extern "C"
#else
#define CRT_C
#endif
#define CRT CRT_C __declspec(dllimport)
#define CRT_INTRINSIC CRT_C __inline __forceinline  // expanded in place by the original's compiler
