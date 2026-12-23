// Unpacking in place: the packed data sits at the end of the buffer it is unpacked into.
#pragma once
#include "fc4.h"

bool LZMA_DecompressInPlace(void* dest, uint32 destSize, void* source, uint32 sourceSize, void* work, uint32 workSize);
bool LZO_DecompressInPlace(void* dest, uint32 destSize, void* source, uint32 sourceSize);
bool EdgeZlib_DecompressInPlace(void* dest, uint32 destSize, void* source, uint32 sourceSize);
