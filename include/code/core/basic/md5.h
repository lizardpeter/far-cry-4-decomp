#pragma once
#include "fc4.h"

struct SMD5Digest {
    unsigned char m_digest[16];

    __forceinline int cmp(const SMD5Digest& other) const { return memcmp(this, &other, sizeof(SMD5Digest)); }
    __forceinline bool operator<(const SMD5Digest& other) const { return cmp(other) < 0; }
};
FC4_SIZE(SMD5Digest, 0x10);

class CMD5Hash {
public:
    __forceinline CMD5Hash() { Start(); }
    void Start();
    void Append(const unsigned char* data, uint32 length);
    void Finish(SMD5Digest& digest);

private:
    uint32 m_buf[16];
    uint32 m_abcd[4];
    uint32 m_msgLength[2];
};
FC4_SIZE(CMD5Hash, 0x58);
