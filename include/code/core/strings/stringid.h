// CStringID: a string's CRC-32. The PC build keeps the number only: the dictionary back to the strings, m_content and
// the checks for conflicts are the Xbox 360 Release build's. `resolve` is left over from it.
#pragma once
#include "fc4.h"

template <int N> class ndFixedString;

class CStringID {
public:
    static const uint32 InvalidID = 0xFFFFFFFF;

    __forceinline CStringID() : m_value(InvalidID) {}
    __forceinline CStringID(const CStringID& id) : m_value(id.m_value) {}  // written out: it is passed by reference
    __forceinline CStringID& operator=(const CStringID& id) { m_value = id.m_value; return *this; }
    __forceinline CStringID(uint32 id) : m_value(id) {}
    __forceinline CStringID(const char* content) { SetContent(content, false, false); }
    __forceinline CStringID(const char* content, uint32 length) { SetContent(content, false, false, length); }

    __forceinline uint32 GetUniqueID() const { return m_value; }
    __forceinline void SetUniqueID(uint32 id) { m_value = id; }
    __forceinline bool IsValid() const { return m_value != InvalidID; }
    __forceinline void SetContent(const char* content) { SetContent(content, false, false); }
    ndFixedString<511> LogStr() const;

    __forceinline bool operator==(const CStringID& id) const { return m_value == id.m_value; }
    __forceinline bool operator!=(const CStringID& id) const { return m_value != id.m_value; }
    __forceinline bool operator<(const CStringID& id) const { return m_value < id.m_value; }

    uint32 m_value;  // private in the original; public here so that inlined callers can be written

private:
    void SetContent(const char* content, bool noCase, bool resolve);
    void SetContent(const char* content, bool noCase, bool resolve, uint32 length);

    friend class CNoCaseStringID;
};
FC4_SIZE(CStringID, 4);

// The CRC of the string in lower case.
class CNoCaseStringID : public CStringID {
public:
    __forceinline CNoCaseStringID() {}
    __forceinline CNoCaseStringID(uint32 id) : CStringID(id) {}
    __forceinline CNoCaseStringID(const char* content) { CStringID::SetContent(content, true, false); }
    __forceinline CNoCaseStringID(const char* content, uint32 length) {
        CStringID::SetContent(content, true, false, length);
    }
    __forceinline void SetContent(const char* content) { CStringID::SetContent(content, true, false); }
};
FC4_SIZE(CNoCaseStringID, 4);
