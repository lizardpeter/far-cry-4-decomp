#include "code/core/xml/base64.h"
#include "code/core/mem/memmng.h"

// Our names for the tables. Characters from 0x7F up aren't in the second: the original reads past it for them.
static const char s_encoding[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
#define NO 0xFF
static const unsigned char s_decoding[128] = {
    NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO,
    NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, 62, NO, NO, NO, 63, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61,
    NO, NO, NO, NO, NO, NO, NO, 0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
    22, 23, 24, 25, NO, NO, NO, NO, NO, NO, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44,
    45, 46, 47, 48, 49, 50, 51, NO, NO, NO, NO};
#undef NO

// 18005A980  code/core/xml/base64.cpp:40
uint32 XmlBase64::GetEncodedBuffSize(uint32 size) { return (size * 4 + 8) / 3 + 1; }

// Three bytes, of which `count` are there, to four characters.
static __forceinline void EncodeBlock(const unsigned char in[3], unsigned char* out, unsigned char count) {
    out[0] = s_encoding[in[0] >> 2];
    out[1] = s_encoding[(in[0] & 3) << 4 | in[1] >> 4];
    out[2] = count > 1 ? s_encoding[(in[1] & 15) << 2 | in[2] >> 6] : '=';
    out[3] = count > 2 ? s_encoding[in[2] & 63] : '=';
}

// 18005A9A0  code/core/xml/base64.cpp:93
void XmlBase64::EncodeBuff(const unsigned char* in, unsigned char*& out, uint32 size) {
    out = (unsigned char*)CMemMng::NMalloc(GetEncodedBuffSize(size), 0);
    uint32 written = 0;
    uint32 read = 0;
    while (read < size) {
        unsigned char block[3];
        unsigned char count = 0;
        while (count < 3 && read < size)
            block[count++] = in[read++];
        for (unsigned char i = count; i < 3; i++)
            block[i] = 0;
        EncodeBlock(block, out + written, count);
        written += 4;
    }
    out[written] = 0;
}

// Four characters to three bytes; returns how many of them count.
static __forceinline uint32 DecodeBlock(const unsigned char in[4], unsigned char* out) {
    uint32 count = 1;
    unsigned char b = s_decoding[in[1]], c = s_decoding[in[2]], d = s_decoding[in[3]];
    out[0] = s_decoding[in[0]] << 2 | b >> 4;
    if (c == 0xFF) {
        out[1] = 0;
    } else {
        out[1] = b << 4 | c >> 2;
        count++;
    }
    if (d == 0xFF) {
        out[2] = 0;
    } else {
        out[2] = c << 6 | d;
        count++;
    }
    return count;
}

// 18005AAF0  code/core/xml/base64.cpp:132  Ends at a null or a '='. White space isn't skipped: it decodes to nonsense.
uint32 XmlBase64::DecodeBuff(const unsigned char* in, unsigned char*& out) {
    uint32 length = (uint32)strlen((const char*)in);
    out = (unsigned char*)CMemMng::NMalloc(length * 3 / 4 + 3, 0);
    uint32 written = 0;
    uint32 size = 0;
    while (*in && *in != '=') {
        unsigned char block[4];
        unsigned char count = 0;
        while (count < 4 && *in && *in != '=')
            block[count++] = *in++;
        while (count < 4)
            block[count++] = 0;
        size += DecodeBlock(block, out + written);
        written += 3;
    }
    out[written] = 0;
    return size;
}
