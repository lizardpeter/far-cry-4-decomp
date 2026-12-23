// Sharing equal structures between objects (partial).
#pragma once
#include "fc4.h"

// FNV-1, 64 bits.
struct SDedupObjectHasher {
    __forceinline SDedupObjectHasher() : m_hash(0xCBF29CE484222325) {}
    __forceinline uint64 GetHash() const { return m_hash; }
    void Add(const void* data, uint32 size);

    uint64 m_hash;
};
