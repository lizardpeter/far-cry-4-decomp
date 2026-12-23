// CMD5Hash
#pragma once
#include "fc4.h"

struct SMD5Digest {
    unsigned char m_digest[16];
};

class CMD5Hash {
public:
    void Start();
    void Append(const unsigned char* data, uint32 dataSize);
    void Finish(SMD5Digest& digest);

private:
    void ProcessBlock();

    union {
        unsigned char m_bytes[64];
        uint32 m_words[16];
    } m_buf;
    uint32 m_abcd[4];
    uint32 m_msgLength[2];  // in bits
};
FC4_SIZE(CMD5Hash, 0x58);
