// CStringID: a CRC-32 of a string (partial).
#pragma once
#include "fc4.h"

class CStringID {
public:
    __forceinline CStringID() : m_value(~0u) {}
    __forceinline CStringID(uint32 id) : m_value(id) {}
    __forceinline CStringID(const CStringID& other) : m_value(other.m_value) {}
    __forceinline CStringID& operator=(const CStringID& other) { m_value = other.m_value; return *this; }

    unsigned int m_value;

private:
    void SetContent(const char* string, bool, bool);
    friend class CShaderHandlerManagerBase;
};
FC4_SIZE(CStringID, 4);
