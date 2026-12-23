#pragma once
#include "fc4.h"

namespace XmlBase64 {
uint32 GetEncodedBuffSize(uint32 size);  // of the text, terminator included
// Both allocate the result; it is the caller's.
void EncodeBuff(const unsigned char* in, unsigned char*& out, uint32 size);
uint32 DecodeBuff(const unsigned char* in, unsigned char*& out);  // returns the size
}  // namespace XmlBase64
