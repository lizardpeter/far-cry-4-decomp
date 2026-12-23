// CSerializationID: the name of a node or attribute, as a string (when known) and its CRC-32.
#pragma once
#include "code/core/strings/stringid.h"

class CSerializationID {
public:
    __forceinline CSerializationID() : m_idString(nullptr) {}
    __forceinline CSerializationID(const char* idString) : m_idString(idString), m_id(idString) {}
    __forceinline CSerializationID(uint32 id, const char* idString) : m_idString(idString), m_id(id) {}

    __forceinline const char* GetString() const { return m_idString; }
    __forceinline const CStringID& GetID() const { return m_id; }
    __forceinline bool operator==(const CSerializationID& other) const { return m_id == other.m_id; }

    const char* m_idString;
    CStringID m_id;
};
FC4_SIZE(CSerializationID, 0x10);
