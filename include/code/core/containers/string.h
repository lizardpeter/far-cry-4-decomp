// ndStringBase: the engine's string, one Gear string. string.hpp has the members the original has out of line.
#pragma once
#include "external/gear/string/gearbasicstring.h"

template <class T> class ndStringBase {
public:
    // A string whose owner is on the stack lives in the frame heap.
    struct StringAlloc {
        static void* StackAlloc(void* parent, uint64 size);
        static bool CanShare(void* data, void* parent, void* owner);
    };
    using Container = Gear::GearBasicString<T, Gear::TagMarker<0>, StringAlloc>;

    static const uint64 npos = ~0ull;

    __forceinline ndStringBase() {}
    __forceinline ndStringBase(const T* s) { m_container.AssignFromCharType(s); }
    __forceinline ndStringBase(const T* s, uint64 length) { m_container.AssignFromCharType(s, length); }
    __forceinline ndStringBase(const ndStringBase& s) : m_container(s.m_container) {}
    __forceinline ndStringBase(const Container& s) : m_container(s) {}
    __forceinline ~ndStringBase() {}
    __forceinline ndStringBase& operator=(const T* s) { m_container.AssignFromCharType(s); return *this; }
    __forceinline ndStringBase& operator=(const ndStringBase& s) { m_container = s.m_container; return *this; }

    uint32 Length() const;
    uint32 Size() const;
    const T* c_str() const;
    bool Empty() const;
    void Append(const T* s);
    __forceinline void Append(const T* s, uint64 length) { m_container.InternalAppend(s, length); }
    __forceinline void Append(const ndStringBase& s) { m_container.Append(s.m_container); }
    __forceinline void Assign(const T* s, uint64 length) { m_container.AssignFromCharType(s, length); }
    void Clear();
    __forceinline void Resize(uint64 length) { m_container.Resize(length, 0); }
    __forceinline void Reserve(uint64 capacity) { m_container.Reserve(capacity); }
    __forceinline void PushBack(const T& c) { m_container.Append(c); }
    ndStringBase Substr(uint64 offset, uint64 count) const;
    __forceinline void Replace(uint64 offset, uint64 count, const T* s) { m_container.Replace(offset, count, s); }
    __forceinline void Erase(uint64 offset, uint64 count) { m_container.Erase(offset, count); }
    uint64 FindFirstNotOf(const T* chars, uint64 position) const;

    __forceinline T& operator[](uint64 i) {  // makes the string its own first
        m_container.Duplicate();
        return m_container.m_string->data[i];
    }

    // The position, or npos.
    __forceinline uint64 FindFirstOf(const T* chars, uint64 position) const {
        uint64 length = m_container.Length_();
        for (uint64 i = position; i < length; i++) {
            for (const T* c = chars; *c; c++) {
                if (*c == m_container.m_string->data[i])
                    return i;
            }
        }
        return npos;
    }
    __forceinline uint64 Find(T c) const { return m_container.Find(c, 0); }
    __forceinline uint64 Find(const T* s, uint64 position) const { return m_container.Find(s, position); }
    __forceinline uint64 ReverseFind(T c) const { return m_container.RFind(c, npos); }

    const ndStringBase operator+(const ndStringBase& s) const;
    const ndStringBase operator+(const T* s) const;
    __forceinline ndStringBase& operator+=(const T* s) { m_container.Append(s); return *this; }
    __forceinline ndStringBase& operator+=(const ndStringBase& s) { m_container.Append(s.m_container); return *this; }
    __forceinline ndStringBase& operator+=(T c) { m_container.Append(c); return *this; }
    bool operator==(const T* s) const;
    __forceinline bool operator==(const ndStringBase& s) const { return m_container == s.m_container; }

    Container m_container;
};
using ndString = ndStringBase<char>;
using ndWString = ndStringBase<unsigned short>;  // the original's wchar_t is an unsigned short
FC4_OFFSET(ndString::Container::Data, data, 0x18);
FC4_OFFSET(ndWString::Container::Data, data, 0x18);
FC4_SIZE(ndString, 8);
FC4_SIZE(ndWString, 8);
