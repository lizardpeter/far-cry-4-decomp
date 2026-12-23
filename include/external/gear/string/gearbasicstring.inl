// GearBasicString's out-of-line members, in the original's order. The addresses are ndStringBase<char>'s and
// ndStringBase<unsigned short>'s instantiations.
#pragma once
#include "external/gear/string/gearbasicstring.h"

namespace Gear {
#define GEAR_STRING_T template <class CharType, class Tag, class Alloc>
#define GEAR_STRING GearBasicString<CharType, Tag, Alloc>

// 18000F750
GEAR_STRING_T GEAR_STRING::GearBasicString(const CharType* src) : m_string(nullptr) { AssignFromCharType(src); }

// 18006F960  gearbasicstring.h:1470
GEAR_STRING_T template <class C> GEAR_STRING::GearBasicString(const C* src, uint64 length) : m_string(nullptr) {
    if (length == UNTIL_ZERO)
        length = Str::StringLength(src);
    AssignFromCharType(src, length);
}

// 180003340  gearbasicstring.h:1607
GEAR_STRING_T uint64 GEAR_STRING::Length() const { return Length_(); }

// 180009F50, 180067D60  gearbasicstring.h:1694
GEAR_STRING_T void GEAR_STRING::Reserve(uint64 capacity) {
    if (!m_string) {
        if (capacity) {
            Init(capacity, 0);
            SetSize(0);
        }
    } else if (capacity > m_string->capacity) {
        Duplicate(capacity - m_string->size, true);
    }
}

// 18000BB90, 1809B4660  gearbasicstring.h:1715
GEAR_STRING_T void GEAR_STRING::ToLower() {
    if (!m_string)
        return;
    Duplicate();
    for (uint64 i = 0; i < Length(); i++)
        m_string->data[i] = Str::ToLower(m_string->data[i]);
}

// 1800C5810, 180F3A960  gearbasicstring.h:1729
GEAR_STRING_T void GEAR_STRING::ToUpper() {
    if (!m_string)
        return;
    Duplicate();
    for (uint64 i = 0; i < Length(); i++)
        m_string->data[i] = Str::ToUpper(m_string->data[i]);
}

// 18006F3D0, 18006F5F0  gearbasicstring.h:1743
GEAR_STRING_T void GEAR_STRING::Swap(GearBasicString& other) {
    GearBasicString temp(*this);
    *this = other;
    other = temp;
}

// 18000D2D0, 180770BA0  gearbasicstring.h:1857
GEAR_STRING_T void GEAR_STRING::Replace(uint64 offset, uint64 count, const CharType* szReplacement) {
    if (!szReplacement)
        return;
    if (offset > Length_()) {
        Append(szReplacement);
        return;
    }
    if (offset + count > Length_()) {
        Erase(offset, UNTIL_ZERO);
        Append(szReplacement);
        return;
    }
    Duplicate();
    for (uint64 i = 0; i < count; i++) {
        if (szReplacement[i] == 0) {
            Erase(offset + i, count - i);
            return;
        }
        Duplicate();
        m_string->data[offset + i] = szReplacement[i];
    }
    if (szReplacement[count] != 0)
        InsertFrom(szReplacement + count, offset + count, UNTIL_ZERO);
}

// 1800EB3E0, 1812E2C40  gearbasicstring.h:1937
GEAR_STRING_T uint32 GEAR_STRING::Replace(CharType oldChar, CharType newChar, uint64 startPosition) {
    if (!m_string || m_string->size == 0 || oldChar == newChar)
        return 0;
    uint32 replaced = 0;
    bool duplicated = false;
    for (uint64 i = startPosition; i < m_string->size; i++) {
        if (m_string->data[i] == oldChar) {
            if (!duplicated) {
                Duplicate();
                duplicated = true;
            }
            replaced++;
            m_string->data[i] = newChar;
        }
    }
    return replaced;
}

// 180009FB0, 180765990  gearbasicstring.h:2071
GEAR_STRING_T void GEAR_STRING::InsertFrom(const CharType* str, uint64 pos, uint64 count) {
    if (count == 0)
        return;
    uint64 myLen = Length_();
    if (count == UNTIL_ZERO)
        count = Str::StringLength(str);
    if (m_string) {
        Duplicate(m_string->capacity < myLen + count ? count : 0, true);
        SetSize(m_string->size + count);
    } else {
        Init(count, 0);
    }
    if (pos < myLen)
        memmove(m_string->data + pos + count, m_string->data + pos, (myLen - pos) * sizeof(CharType));
    memcpy(m_string->data + pos, str, count * sizeof(CharType));
}

// 18000BDC0, 18006A1E0  gearbasicstring.h
GEAR_STRING_T void GEAR_STRING::Append(CharType c) { InternalAppend(&c, 1); }

// SubStr, inlined where the original uses it
GEAR_STRING_T __forceinline GEAR_STRING GEAR_STRING::SubStr(uint64 first, uint64 count) const {
    if (count > Length_() - first)
        count = Length_() - first;
    uint64 last = first + count;
    if (last == UNTIL_ZERO)
        last = Length_();
    count = last - first;
    GearBasicString result(count, 0);
    if (count)
        memcpy(result.m_string->data, m_string->data + first, count * sizeof(CharType));
    return result;
}

// 180006170  gearbasicstring.h:2473
GEAR_STRING_T long GEAR_STRING::Compare(const GearBasicString& other) const {
    return InternalStringCompare(CStr(), Length_(), other.CStr(), other.Length_());
}

// 18001DE90, 180FE29C0  gearbasicstring.h:2491
GEAR_STRING_T long GEAR_STRING::Compare(uint64 pos, uint64 len, const CharType* string) const {
    const CharType* empty = (const CharType*)L"";
    const CharType* mine = empty;
    uint64 myLen = 0;
    if (m_string) {
        myLen = Length_() - pos;
        if (len < myLen)
            myLen = len;
        mine = m_string->data + pos;
    }
    return InternalStringCompare(mine, myLen, string ? string : empty, len);
}

// 180009E40, 180064A10  gearbasicstring.h:2503
GEAR_STRING_T void GEAR_STRING::Resize(uint64 newSize, CharType value) {
    if (!m_string) {
        Init(newSize, value);
        return;
    }
    if (newSize == 0) {
        Release(m_string);
        return;
    }
    Data* old = m_string;
    uint64 oldSize = old->size;
    if (newSize == oldSize && old->capacity == oldSize)  // never true: the capacity counts the terminator
        return;
    Init(newSize, 0);
    if (newSize <= oldSize) {
        memcpy(m_string->data, old->data, newSize * sizeof(CharType));
    } else {
        memcpy(m_string->data, old->data, oldSize * sizeof(CharType));
        CharType* added = m_string->data + oldSize;
        for (uint32 i = 0; i < newSize - oldSize; i++)
            added[i] = value;
    }
    SetSize(newSize);
    Release(old);
}

// 18000D410  gearbasicstring.h:2553
GEAR_STRING_T GEAR_STRING& GEAR_STRING::operator=(const GearBasicString& src) {
    if (&src == this)
        return *this;
    Data* old = m_string;
    if (old != src.m_string) {
        Acquire(src);
        if (old)
            Release(old);
    }
    return *this;
}

// 18000BC00
GEAR_STRING_T GEAR_STRING& GEAR_STRING::operator+=(const CharType* str) {
    Append(str);
    return *this;
}

// 18000D860, 18000C390  gearbasicstring.h:2592
GEAR_STRING_T template <class C> const GEAR_STRING& GEAR_STRING::AssignFromCharType(const C* string, uint64 len) {
    if (!string || len == 0) {
        Release();
        return *this;
    }
    bool reuse = m_string && m_string->refCount <= 1 && len < m_string->capacity;
    if (!reuse)
        InternalGrow(len);
    memcpy(m_string->data, string, len * sizeof(CharType));
    if (reuse) {
        m_string->size = len;
        m_string->data[len] = 0;
    }
    return *this;
}

// 180020CA0, 180544F10  gearbasicstring.h:2688
GEAR_STRING_T bool GEAR_STRING::operator==(const GearBasicString& src) const {
    if ((!m_string || m_string->size == 0) && !src.m_string)
        return true;
    if (!m_string && src.m_string && src.m_string->size == 0)
        return true;
    if (!m_string || !src.m_string)
        return false;
    return InternalStringCompare(m_string->data, m_string->size, src.m_string->data, src.m_string->size) == 0;
}

// 180061F30  gearbasicstring.h:2700
GEAR_STRING_T bool GEAR_STRING::operator==(const CharType* src) const {
    if (!m_string)
        return *src == 0;
    return InternalStringCompare(m_string->data, m_string->size, src) == 0;
}

// 180082CE0  gearbasicstring.h:2727
GEAR_STRING_T bool GEAR_STRING::operator!=(const CharType* src) const { return !(*this == src); }

// 180008700, 180007D00  gearbasicstring.h:2899
GEAR_STRING_T void GEAR_STRING::Init(uint64 length, CharType c) { Init(length, 0, true, c); }

// 180007B70, 180007C30  gearbasicstring.h:2905
GEAR_STRING_T void GEAR_STRING::Init(uint64 length, uint64 extendSize, bool initBuffer, CharType c) {
    if (length == 0 && extendSize == 0) {
        m_string = nullptr;
        return;
    }
    // The size of a character is counted twice, so a wide string's block is twice what it needs.
    m_string = (Data*)Alloc::StackAlloc(
        this, (uint32)((sizeof(Data) + (length + extendSize + 1) * sizeof(CharType)) * sizeof(CharType)));
    m_string->refCount = 1;
    m_string->size = length;
    m_string->capacity = length + extendSize + 1;
    if (initBuffer) {
        CharType* data = m_string->data;
        for (uint32 i = 0; i < length; i++)
            data[i] = c;
    }
    m_string->data[length] = 0;
}

// 180009230, 1800092E0  gearbasicstring.h:2957  makes the block this string's own, with room for `toAdd` more
GEAR_STRING_T void GEAR_STRING::Duplicate(uint64 toAdd, bool initNewBuffer) {
    bool full = m_string->size + toAdd >= m_string->capacity;
    if (_InterlockedExchangeAdd(&m_string->refCount, 0) <= 1 && !full)
        return;
    Data* old = m_string;
    uint64 extend = old->size < 0x19000 ? old->size : 0x19000;
    if (extend < toAdd)
        extend = toAdd;
    Init(old->size, extend, initNewBuffer, 0);
    if (old != m_string) {
        if (m_string && initNewBuffer)
            memcpy(m_string->data, old->data, old->size * sizeof(CharType));
        Release(old);
    }
}

// 18000C300, 18006CB90  gearbasicstring.h:3007
GEAR_STRING_T void GEAR_STRING::Acquire(const GearBasicString& src) {
    if (!src.m_string) {
        m_string = nullptr;
        return;
    }
    _InterlockedExchangeAdd(&src.m_string->refCount, 1);
    m_string = src.m_string;
    if (!Alloc::CanShare(m_string, this, const_cast<GearBasicString*>(&src)))
        Duplicate();
}

// `s2` ends at its terminator. Inlined where the original uses it.
GEAR_STRING_T __forceinline long GEAR_STRING::InternalStringCompare(const CharType* s1, uint64 len1,
                                                                    const CharType* s2) const {
    while (len1) {
        CharType c1 = *s1++;
        CharType c2 = *s2++;
        len1--;
        if (c1 != c2)
            return c1 - c2;
        if (c2 == 0)
            return 0;
    }
    return *s2 ? -1 : 0;
}

// 1800033B0, 181D08740  gearbasicstring.h:3053
GEAR_STRING_T long GEAR_STRING::InternalStringCompare(const CharType* s1, uint64 len1, const CharType* s2,
                                                      uint64 len2) const {
    if (len1 == 0 && len2 == 0)
        return 0;
    while (len1 && len2) {
        if (*s1++ != *s2++)
            break;
        len1--;
        len2--;
    }
    if (len1 == 0 && len2 != 0)
        return -1;
    if (len1 != 0 && len2 == 0)
        return 1;
    return s1[-1] - s2[-1];
}

// 180003290, 180754730  gearbasicstring.h:3106
GEAR_STRING_T const CharType* GEAR_STRING::InternalStringFind(const CharType* s, uint64 len,
                                                              const CharType* subs) const {
    if (*subs == 0 || len == 0)
        return s;
    for (; len; s++, len--) {
        if (*s != *subs)
            continue;
        const CharType* p = subs;
        uint64 left = len;
        while (left && *p && *p == s[p - subs]) {
            p++;
            left--;
        }
        if (*p == 0)
            return s;
        if (left == 0)
            return nullptr;
    }
    return nullptr;
}

// 1800087B0  gearbasicstring.h:3207
GEAR_STRING_T const CharType* GEAR_STRING::InternalStringRFind(uint64 pos, const CharType* subStr, uint64 len) const {
    if (len == UNTIL_ZERO)
        len = Str::StringLength(subStr);
    if (len == 0)
        return m_string->data + pos;
    if (len > m_string->size)
        return nullptr;
    if (len > m_string->size - pos)
        pos = m_string->size - len;
    for (const CharType* s = m_string->data + pos;; s--) {
        if (*s == *subStr && Str::StringComparator(s, subStr, (uint32)len) == 0)
            return s;
        if (s == m_string->data)
            return nullptr;
    }
}

// 18000A0A0, 180067DC0  gearbasicstring.h:3255
GEAR_STRING_T void GEAR_STRING::InternalAppend(const CharType* str, uint64 count) {
    if (count == 0 || !str)
        return;
    if (!m_string) {
        Reserve(count);
    } else if (str >= m_string->data && str < m_string->data + m_string->size) {
        // a part of this string: it moves with the block
        uint64 offset = (const char*)str - (const char*)m_string;
        Duplicate(count, true);
        str = (const CharType*)((const char*)m_string + offset);
    } else {
        Duplicate(count, true);
    }
    memcpy(m_string->data + m_string->size, str, count * sizeof(CharType));
    SetSize(m_string->size + count);
}

// 18000C290, 18000AFA0  gearbasicstring.h:3289
GEAR_STRING_T void GEAR_STRING::InternalGrow(uint64 newSize) {
    if (m_string)
        Duplicate(newSize > m_string->size ? newSize - m_string->size : 0, true);
    else
        Init(newSize, 0);
    if (m_string)
        SetSize(newSize);
}

// 1800EB8E0  gearbasicstring.h:3340
GEAR_STRING_T typename GEAR_STRING::Iterator GEAR_STRING::Begin() {
    if (m_string)
        Duplicate();
    else
        Reserve(1);
    return Iterator(m_string->data);
}

// 1801558D0  gearbasicstring.h:3351
GEAR_STRING_T typename GEAR_STRING::Iterator GEAR_STRING::End() {
    if (m_string)
        Duplicate();
    else
        Reserve(1);
    return Iterator(m_string->data + Length_());
}

// 18000BC80, 18076B0F0  gearbasicstring.h:3468
GEAR_STRING_T GEAR_STRING& GEAR_STRING::Erase(uint64 pos, uint64 count) {
    if (!m_string || m_string->size == 0 || count == 0)
        return *this;
    Duplicate();
    if (count == UNTIL_ZERO) {
        m_string->data[pos] = m_string->data[m_string->size];
        m_string->size = pos;
    } else {
        if (pos + count > m_string->size)
            count = m_string->size - pos;
        for (; pos <= m_string->size - count; pos++)
            m_string->data[pos] = m_string->data[pos + count];
        m_string->size -= count;
    }
    m_string->data[m_string->size] = 0;
    return *this;
}

// 180F3D780  gearbasicstring.h:3520
GEAR_STRING_T typename GEAR_STRING::Iterator GEAR_STRING::Erase(Iterator& first, Iterator& last) {
    CharType* begin = Begin().m_ptr;
    uint64 firstPos = first.m_ptr - begin;
    uint64 lastPos = last.m_ptr - begin;
    Erase(firstPos, lastPos - firstPos);
    return Iterator(m_string->data + firstPos);
}
}  // namespace Gear
