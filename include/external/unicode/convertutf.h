// Unicode, Inc.'s converter, as the engine links it. The start pointers move past what was read and written; the result
// tells why it stopped.
#pragma once

enum ConversionResult { conversionOK, sourceExhausted, targetExhausted, sourceIllegal };
enum ConversionFlags { strictConversion, lenientConversion };

extern "C" ConversionResult ConvertUTF16toUTF8(const unsigned short** sourceStart, const unsigned short* sourceEnd,
                                               char** targetStart, char* targetEnd, ConversionFlags flags);
extern "C" ConversionResult ConvertUTF8toUTF16(const char** sourceStart, const char* sourceEnd,
                                               unsigned short** targetStart, unsigned short* targetEnd,
                                               ConversionFlags flags);
