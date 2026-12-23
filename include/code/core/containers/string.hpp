// ndStringBase's out-of-line members. src/code/core/containers/string.cpp instantiates them.
#pragma once
#include "code/core/containers/string.h"
#include "external/gear/string/gearbasicstring.inl"

// 180003410  string.h:22
template <class T> void* ndStringBase<T>::StringAlloc::StackAlloc(void* parent, uint64 size) {
    if (CMemMng::AddressOnStack(parent))
        return CMemMng::FrameAlloc((unsigned int)size);
    return CMemMng::NMalloc((uint32)size, 4);
}

// 180003350  string.h:31  one block for two strings only when both and it live in the same place
template <class T> bool ndStringBase<T>::StringAlloc::CanShare(void* data, void* parent, void* owner) {
    bool dataInFrame = CMemMng::AddressInFrameAlloc(data);
    bool parentOnStack = CMemMng::AddressOnStack(parent);
    bool ownerOnStack = CMemMng::AddressOnStack(owner);
    return parentOnStack == ownerOnStack && parentOnStack == dataInFrame;
}

// 180005EE0
template <class T> uint32 ndStringBase<T>::Length() const { return (uint32)m_container.Length_(); }

// 180005EE0
template <class T> uint32 ndStringBase<T>::Size() const { return (uint32)m_container.Length_(); }

// 180006210, 180006100
template <class T> const T* ndStringBase<T>::c_str() const { return m_container.CStr(); }

// 1800073A0
template <class T> bool ndStringBase<T>::Empty() const { return m_container.Empty(); }

// 18000D150
template <class T> void ndStringBase<T>::Append(const T* s) { m_container.Append(s); }

// 18187F550
template <class T> void ndStringBase<T>::Clear() { m_container.Release(); }

// 1800084D0
template <class T> uint64 ndStringBase<T>::FindFirstNotOf(const T* chars, uint64 position) const {
    uint64 length = m_container.Length_();
    for (uint64 i = position; i < length; i++) {
        const T* c = chars;
        while (*c && *c != m_container.m_string->data[i])
            c++;
        if (*c == 0)
            return i;
    }
    return npos;
}

// 180010590, 1807B6E80  string.hpp:179
template <class T> ndStringBase<T> ndStringBase<T>::Substr(uint64 offset, uint64 count) const {
    ndStringBase result;
    result.m_container = m_container.SubStr(offset, count);
    return result;
}

// 18000F4E0, 180774E20  string.hpp:282
template <class T> const ndStringBase<T> ndStringBase<T>::operator+(const ndStringBase& s) const {
    Container sum(m_container);
    sum.Append(s.m_container);
    return ndStringBase(sum);
}

// 18000F0F0, 1800F1410  string.hpp:294
template <class T> const ndStringBase<T> ndStringBase<T>::operator+(const T* s) const {
    Container sum(m_container);
    sum.Append(s);
    return ndStringBase(sum);
}

// 1800073C0  string.hpp:326
template <class T> bool ndStringBase<T>::operator==(const T* s) const { return m_container == s; }
