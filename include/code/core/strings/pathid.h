#pragma once
#include "code/core/containers/string.h"

class CPathID {
public:
    enum EFormat { eAutoFormat = 0, eNoPathFormat = 1, eNoExtensionFormat = 2, eNoFormat = 0xffff };

    CPathID();
    CPathID(uint64 id);
    __forceinline uint64 GetUniqueID() const { return m_value; }
    __forceinline bool IsValid() const { return m_value != ~0ull; }
    __forceinline bool operator==(const CPathID& other) const { return m_value == other.m_value; }
    CPathID(const char* path);
    CPathID(const char* path, EFormat format);
    void SetContent(const char* path);
    ndStringBase<char> LogStr() const;

    uint64 m_value;  // CRC-64 of the formatted, lower-cased path; all ones for no path

private:
    void SetContentPrivate(const char* path, EFormat format);
};
FC4_SIZE(CPathID, 8);
