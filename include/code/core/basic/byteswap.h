// Byte swapping. The original has this as an intrinsic inside its swapping templates; the names here are ours.
#pragma once
#include "fc4.h"

__forceinline uint32 SwapBytes(uint32 v) { return __builtin_bswap32(v); }
