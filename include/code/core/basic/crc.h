// code/core/basic/crc.h (partial)
#pragma once
#include "fc4.h"

// CRC-32 (zlib's). The previous CRC is a finished one, so blocks can be chained.
uint32 AppendToCRC(uint32 previousCRC, const char* rawData, uint32 size);
uint32 CreateCRC(const char* string);
uint32 CreateCRC(const char* rawData, uint32 len);
uint32 CreateCRCNoCase(const char* rawData, uint32 len);
uint32 CreateCRCNoCase(const char* string);

// CRC-64 with the ISO 3309 polynomial, starting at 0, not inverted.
uint64 AppendToCRC64(uint64 previousCRC, const char* rawData, uint32 bytes);
uint64 CreateCRC64(const char* string);
uint64 CreateCRC64(const char* rawData, uint32 len);
uint64 CreateCRC64NoCase(const char* string);
