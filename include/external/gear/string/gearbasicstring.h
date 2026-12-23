// Gear::GearBasicString: a copy-on-write string, one pointer to a reference-counted block. The members the original has
// out of line are declared here and defined in gearbasicstring.inl (src/external/gear/string/gearbasicstring.cpp
// instantiates them); inline ones are forced inline here.
#pragma once
#include "fc4.h"
#include "code/core/mem/memmng.h"
#include "external/gear/string/str.h"

extern "C" long _InterlockedExchangeAdd(long volatile*, long);
#pragma intrinsic(_InterlockedExchangeAdd)

template <class T> class ndStringBase;

namespace Gear {
template <int N> class TagMarker;

// Alloc supplies the storage: StackAlloc(owner, bytes), and CanShare, whether two owners may share one block.
template <class CharType, class Tag, class Alloc> class GearBasicString : public Alloc {
public:
    struct Data {
        long refCount;
        uint64 size;
        uint64 capacity;  // terminator included
        CharType data[1];
    };

    class ConstIterator {
    public:
        __forceinline ConstIterator(CharType* p) : m_ptr(p) {}
        CharType* m_ptr;  // our name
    };
    class Iterator : public ConstIterator {
    public:
        __forceinline Iterator(CharType* p) : ConstIterator(p) {}
    };

    static const uint64 UNTIL_ZERO = ~0ull;

    __forceinline GearBasicString() : m_string(nullptr) {}
    __forceinline GearBasicString(const GearBasicString& src) { Acquire(src); }
    __forceinline GearBasicString(uint64 length, CharType c) { Init(length, c); }
    GearBasicString(const CharType* src);
    template <class C> GearBasicString(const C* src, uint64 length);
    __forceinline ~GearBasicString() { Release(); }

    uint64 Length() const;
    __forceinline const CharType* CStr() const;
    __forceinline bool Empty() const { return Length_() == 0; }
    void ToLower();
    void ToUpper();
    void Swap(GearBasicString& other);
    void Replace(uint64 offset, uint64 count, const CharType* szReplacement);
    uint32 Replace(CharType oldChar, CharType newChar, uint64 startPosition);
    void InsertFrom(const CharType* str, uint64 pos, uint64 count);
    __forceinline void Append(const CharType* str) {
        if (str)
            InternalAppend(str, Str::StringLength(str));
    }
    __forceinline void Append(const GearBasicString& str) {
        if (str.m_string)
            InternalAppend(str.m_string->data, str.m_string->size);
    }
    void Append(CharType c);
    // The position, or -1.
    __forceinline long Find(const CharType* str, uint64 startPosition) const {
        if (!m_string || startPosition >= m_string->size)
            return -1;
        const CharType* found =
            InternalStringFind(m_string->data + startPosition, m_string->size - startPosition, str);
        return found ? (long)(found - m_string->data) : -1;
    }
    __forceinline long Find(CharType c, uint64 startPosition) const {
        if (!m_string)
            return -1;
        for (uint64 i = startPosition; i < m_string->size; i++) {
            if (m_string->data[i] == c)
                return (long)i;
        }
        return -1;
    }
    __forceinline long RFind(CharType c, uint64 startPosition) const {
        const CharType* found = m_string ? InternalStringRFind(startPosition, c) : nullptr;
        return found ? (long)(found - m_string->data) : -1;
    }
    __forceinline GearBasicString SubStr(uint64 first, uint64 count) const;
    void Resize(uint64 newSize, CharType value);
    void Reserve(uint64 capacity);
    long Compare(const GearBasicString& other) const;
    long Compare(uint64 pos, uint64 len, const CharType* string) const;
    GearBasicString& operator=(const GearBasicString& src);
    __forceinline GearBasicString& operator=(const CharType* src) {
        AssignFromCharType(src);
        return *this;
    }
    GearBasicString& operator+=(const CharType* str);
    bool operator==(const GearBasicString& src) const;
    bool operator==(const CharType* src) const;
    bool operator!=(const CharType* src) const;
    Iterator Begin();
    Iterator End();
    Iterator Erase(Iterator& first, Iterator& last);
    GearBasicString& Erase(uint64 pos, uint64 count);

    __forceinline void Release() {  // our name
        if (m_string)
            Release(m_string);
    }

    // private in the original; public here so that inlined callers can be written
    Data* m_string;

private:
    void Init(uint64 length, uint64 extendSize, bool initBuffer, CharType c);
    void Init(uint64 length, CharType c);
    void Duplicate(uint64 toAdd, bool initNewBuffer);
    __forceinline void Duplicate() { Duplicate(0, true); }
    __forceinline void Release(Data*& data) {
        if (_InterlockedExchangeAdd(&data->refCount, -1) == 1)
            CMemMng::FrameFree(data);
        data = nullptr;
    }
    void Acquire(const GearBasicString& src);
    template <class C> const GearBasicString& AssignFromCharType(const C* string);
    template <class C> const GearBasicString& AssignFromCharType(const C* string, uint64 len);
    __forceinline long InternalStringCompare(const CharType* s1, uint64 len1, const CharType* s2) const;
    long InternalStringCompare(const CharType* s1, uint64 len1, const CharType* s2, uint64 len2) const;
    const CharType* InternalStringFind(const CharType* s, uint64 len, const CharType* subs) const;
    __forceinline const CharType* InternalStringRFind(uint64 pos, CharType c) const {
        const CharType* s = m_string->data + (pos < m_string->size ? pos : m_string->size - 1);
        for (; s >= m_string->data; s--) {
            if (*s == c)
                return s;
        }
        return nullptr;
    }
    // `len` is a const uint64 in the original, which MSVC decorates as another type and clang doesn't: hence the name.
    const CharType* InternalStringRFind(uint64 pos, const CharType* subStr, uint64 len) const
        __asm__("?InternalStringRFind@?$GearBasicString@DV?$TagMarker@$0A@@Gear@@UStringAlloc@?$ndStringBase@D@@@Gear@@"
                "AEBAPEBD_KPEBD_K@Z");
    void InternalAppend(const CharType* str, uint64 count);
    void InternalGrow(uint64 newSize);

    __forceinline uint64 Length_() const { return m_string ? m_string->size : 0; }  // Length, inlined
    __forceinline void SetSize(uint64 size) {  // our name
        m_string->size = size;
        m_string->data[m_string->size] = 0;
    }

    template <class T> friend class ::ndStringBase;
};

template <class CharType, class Tag, class Alloc>
__forceinline const CharType* GearBasicString<CharType, Tag, Alloc>::CStr() const {
    if (!m_string) {
        static const CharType EMPTY_STRING = 0;
        return &EMPTY_STRING;
    }
    return m_string->data;
}

// 18000E4B0  gearbasicstring.h:2585  here because the original has it out of line for char only
template <class CharType, class Tag, class Alloc>
template <class C>
const GearBasicString<CharType, Tag, Alloc>& GearBasicString<CharType, Tag, Alloc>::AssignFromCharType(
    const C* string) {
    return AssignFromCharType(string, string ? Str::StringLength(string) : 0);
}
}  // namespace Gear
