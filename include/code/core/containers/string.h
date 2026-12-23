// ndStringBase<char>: the engine's string, one Gear string.
#pragma once
#include "external/gear/string/gearbasicstring.h"

template <class T> class ndStringBase {
public:
    struct StringAlloc;
    using Container = Gear::GearBasicString<T, Gear::TagMarker<0>, StringAlloc>;

    __forceinline ndStringBase() {}
    __forceinline ndStringBase(const T* s) { m_container.AssignFromCharType(s); }
    __forceinline ndStringBase(const T* s, uint64 length) { m_container.AssignFromCharType(s, length); }
    __forceinline ndStringBase(const ndStringBase& s) : m_container(s.m_container) {}
    __forceinline ndStringBase& operator=(const T* s) { m_container.AssignFromCharType(s); return *this; }
    __forceinline void Assign(const T* s, uint64 length) { m_container.AssignFromCharType(s, length); }  // our name

    uint32 Length() const;
    uint32 Size() const;
    const T* c_str() const;
    bool Empty() const;
    void Append(const T* s);
    void Clear();
    ndStringBase Substr(uint64 position, uint64 count) const;
    uint64 FindFirstNotOf(const T* chars, uint64 position) const;

    Container m_container;
};
using ndString = ndStringBase<char>;
FC4_SIZE(ndString, 8);
