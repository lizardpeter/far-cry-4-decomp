// Gear::GearBasicString<char>: a copy-on-write string, one pointer to a reference-counted block. Members the original has
// out of line are only declared, so they come from the original; inline ones are forced inline here.
#pragma once
#include "fc4.h"
#include "code/core/mem/memmng.h"

extern "C" long _InterlockedExchangeAdd(long volatile*, long);
#pragma intrinsic(_InterlockedExchangeAdd)

template <class T> class ndStringBase;

namespace Gear {
template <int N> class TagMarker;

struct StringBlock {  // our name: the header in front of the characters
    long refCount;
    uint64 length;
    uint64 capacity;  // terminator included
    char data[1];
};
FC4_OFFSET(StringBlock, data, 0x18);

template <class CharType, class Tag, class Alloc> class GearBasicString {
public:
    __forceinline GearBasicString() : m_block(nullptr) {}
    __forceinline GearBasicString(const GearBasicString& s) { Acquire(s); }
    __forceinline ~GearBasicString() { Release(); }
    __forceinline void Release() {  // our name
        if (m_block && _InterlockedExchangeAdd(&m_block->refCount, -1) == 1)
            CMemMng::FrameFree(m_block);
    }

    uint64 Length() const;
    void Resize(uint64 length, CharType fill);
    void Reserve(uint64 capacity);
    void ToLower();
    void ToUpper();
    void Append(CharType c);
    void Swap(GearBasicString& other);
    long Compare(const GearBasicString& other) const;
    GearBasicString& Erase(uint64 position, uint64 count);
    void Replace(uint64 position, uint64 count, const CharType* string);

    __forceinline const CharType* CStr() const {
        static const CharType EMPTY_STRING = 0;
        return m_block ? m_block->data : &EMPTY_STRING;
    }

    // private in the original; public here so that inlined callers can be written
    StringBlock* m_block;

private:
    void Init(uint64 length, uint64 extra, bool fill, CharType c);
    void Duplicate(uint64 toAdd, bool copy);
    void InternalAppend(const CharType* string, uint64 length);
    void Acquire(const GearBasicString& src);
    template <class C> const GearBasicString& AssignFromCharType(const C* string);
    template <class C> const GearBasicString& AssignFromCharType(const C* string, uint64 length);
    template <class T> friend class ::ndStringBase;
};
}  // namespace Gear
