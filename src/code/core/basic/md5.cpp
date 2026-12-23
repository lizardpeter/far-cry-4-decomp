#include "code/core/basic/md5.h"

static __forceinline uint32 F(uint32 x, uint32 y, uint32 z) { return (x & y) | (~x & z); }
static __forceinline uint32 G(uint32 x, uint32 y, uint32 z) { return (x & z) | (y & ~z); }
static __forceinline uint32 H(uint32 x, uint32 y, uint32 z) { return x ^ y ^ z; }
static __forceinline uint32 I(uint32 x, uint32 y, uint32 z) { return y ^ (x | ~z); }

// code/core/basic/md5.cpp, inlined. RFC 1321.
__forceinline void CMD5Hash::ProcessBlock() {
    const uint32* x = m_buf.m_words;
    uint32 a = m_abcd[0], b = m_abcd[1], c = m_abcd[2], d = m_abcd[3];

#define STEP(f, a, b, c, d, k, s, t)    \
    a += f(b, c, d) + x[k] + t##u;      \
    a = ((a << s) | (a >> (32 - s))) + b;

    STEP(F, a, b, c, d, 0, 7, 0xD76AA478) STEP(F, d, a, b, c, 1, 12, 0xE8C7B756)
    STEP(F, c, d, a, b, 2, 17, 0x242070DB) STEP(F, b, c, d, a, 3, 22, 0xC1BDCEEE)
    STEP(F, a, b, c, d, 4, 7, 0xF57C0FAF) STEP(F, d, a, b, c, 5, 12, 0x4787C62A)
    STEP(F, c, d, a, b, 6, 17, 0xA8304613) STEP(F, b, c, d, a, 7, 22, 0xFD469501)
    STEP(F, a, b, c, d, 8, 7, 0x698098D8) STEP(F, d, a, b, c, 9, 12, 0x8B44F7AF)
    STEP(F, c, d, a, b, 10, 17, 0xFFFF5BB1) STEP(F, b, c, d, a, 11, 22, 0x895CD7BE)
    STEP(F, a, b, c, d, 12, 7, 0x6B901122) STEP(F, d, a, b, c, 13, 12, 0xFD987193)
    STEP(F, c, d, a, b, 14, 17, 0xA679438E) STEP(F, b, c, d, a, 15, 22, 0x49B40821)

    STEP(G, a, b, c, d, 1, 5, 0xF61E2562) STEP(G, d, a, b, c, 6, 9, 0xC040B340)
    STEP(G, c, d, a, b, 11, 14, 0x265E5A51) STEP(G, b, c, d, a, 0, 20, 0xE9B6C7AA)
    STEP(G, a, b, c, d, 5, 5, 0xD62F105D) STEP(G, d, a, b, c, 10, 9, 0x02441453)
    STEP(G, c, d, a, b, 15, 14, 0xD8A1E681) STEP(G, b, c, d, a, 4, 20, 0xE7D3FBC8)
    STEP(G, a, b, c, d, 9, 5, 0x21E1CDE6) STEP(G, d, a, b, c, 14, 9, 0xC33707D6)
    STEP(G, c, d, a, b, 3, 14, 0xF4D50D87) STEP(G, b, c, d, a, 8, 20, 0x455A14ED)
    STEP(G, a, b, c, d, 13, 5, 0xA9E3E905) STEP(G, d, a, b, c, 2, 9, 0xFCEFA3F8)
    STEP(G, c, d, a, b, 7, 14, 0x676F02D9) STEP(G, b, c, d, a, 12, 20, 0x8D2A4C8A)

    STEP(H, a, b, c, d, 5, 4, 0xFFFA3942) STEP(H, d, a, b, c, 8, 11, 0x8771F681)
    STEP(H, c, d, a, b, 11, 16, 0x6D9D6122) STEP(H, b, c, d, a, 14, 23, 0xFDE5380C)
    STEP(H, a, b, c, d, 1, 4, 0xA4BEEA44) STEP(H, d, a, b, c, 4, 11, 0x4BDECFA9)
    STEP(H, c, d, a, b, 7, 16, 0xF6BB4B60) STEP(H, b, c, d, a, 10, 23, 0xBEBFBC70)
    STEP(H, a, b, c, d, 13, 4, 0x289B7EC6) STEP(H, d, a, b, c, 0, 11, 0xEAA127FA)
    STEP(H, c, d, a, b, 3, 16, 0xD4EF3085) STEP(H, b, c, d, a, 6, 23, 0x04881D05)
    STEP(H, a, b, c, d, 9, 4, 0xD9D4D039) STEP(H, d, a, b, c, 12, 11, 0xE6DB99E5)
    STEP(H, c, d, a, b, 15, 16, 0x1FA27CF8) STEP(H, b, c, d, a, 2, 23, 0xC4AC5665)

    STEP(I, a, b, c, d, 0, 6, 0xF4292244) STEP(I, d, a, b, c, 7, 10, 0x432AFF97)
    STEP(I, c, d, a, b, 14, 15, 0xAB9423A7) STEP(I, b, c, d, a, 5, 21, 0xFC93A039)
    STEP(I, a, b, c, d, 12, 6, 0x655B59C3) STEP(I, d, a, b, c, 3, 10, 0x8F0CCC92)
    STEP(I, c, d, a, b, 10, 15, 0xFFEFF47D) STEP(I, b, c, d, a, 1, 21, 0x85845DD1)
    STEP(I, a, b, c, d, 8, 6, 0x6FA87E4F) STEP(I, d, a, b, c, 15, 10, 0xFE2CE6E0)
    STEP(I, c, d, a, b, 6, 15, 0xA3014314) STEP(I, b, c, d, a, 13, 21, 0x4E0811A1)
    STEP(I, a, b, c, d, 4, 6, 0xF7537E82) STEP(I, d, a, b, c, 11, 10, 0xBD3AF235)
    STEP(I, c, d, a, b, 2, 15, 0x2AD7D2BB) STEP(I, b, c, d, a, 9, 21, 0xEB86D391)
#undef STEP

    m_abcd[0] += a;
    m_abcd[1] += b;
    m_abcd[2] += c;
    m_abcd[3] += d;
}

// 180001C60  code/core/basic/md5.cpp:88
void CMD5Hash::Start() {
    m_abcd[0] = 0x67452301;
    m_abcd[1] = 0xEFCDAB89;
    m_abcd[2] = 0x98BADCFE;
    m_abcd[3] = 0x10325476;
    m_msgLength[0] = m_msgLength[1] = 0;
}

// 180003570  code/core/basic/md5.cpp:99
void CMD5Hash::Append(const unsigned char* data, uint32 dataSize) {
    uint32 used = m_msgLength[0] / 8 % sizeof(m_buf);
    while (dataSize) {
        uint32 count = sizeof(m_buf) - used;
        if (dataSize < count)
            count = dataSize;
        m_msgLength[0] += count * 8;
        memcpy(m_buf.m_bytes + used, data, count);
        dataSize -= count;
        data += count;
        used += count;
        if (used >= sizeof(m_buf)) {
            if (!m_msgLength[0])  // 512 MB: the count wraps at the end of a block
                m_msgLength[1]++;
            ProcessBlock();
            used = 0;
        }
    }
}

// 180003E10  code/core/basic/md5.cpp:131
void CMD5Hash::Finish(SMD5Digest& digest) {
    static const unsigned char padding[64] = {0x80};
    uint32 length[2] = {m_msgLength[0], m_msgLength[1]};
    Append(padding, (0u - 8 - length[0] / 8) % sizeof(m_buf));  // 0 bytes when the length already ends at 56
    Append((const unsigned char*)length, sizeof(length));
    for (int i = 0; i < 16; i++)
        digest.m_digest[i] = ((const unsigned char*)m_abcd)[i];
}
