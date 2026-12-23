// ndFixedString: a string of at most N characters in place (partial).
#pragma once
#include "fc4.h"

template <int N> class ndFixedString {
public:
    static const uint64 s_staticMaxSize = N;

    __forceinline ndFixedString() : m_size(0) { m_container[0] = 0; }
    __forceinline ndFixedString(const char* s) { Assign(s, strlen(s)); }

    __forceinline uint64 Size() const { return m_size; }
    __forceinline const char* c_str() const { return m_container; }
    __forceinline void Assign(const char* s, uint64 size) {
        m_size = size < s_staticMaxSize ? size : s_staticMaxSize;
        memcpy(m_container, s, m_size);
        m_container[m_size] = 0;
    }

    char m_container[N + 1];
    uint64 m_size;
};
FC4_OFFSET(ndFixedString<511>, m_size, 0x200);
