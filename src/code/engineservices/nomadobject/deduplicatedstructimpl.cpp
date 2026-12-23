#include "code/engineservices/nomadobject/deduplicatedstruct.h"

// 1800BABF0  code/engineservices/nomadobject/deduplicatedstructimpl.cpp:22
void SDedupObjectHasher::Add(const void* data, uint32 size) {
    const unsigned char* bytes = (const unsigned char*)data;
    uint64 hash = m_hash;
    for (uint32 i = 0; i < size; i++)
        hash = hash * 0x100000001B3 ^ bytes[i];
    m_hash = hash;
}
