// An ndVector<T*> for classes whose PushBack the original has only inlined. Not part of the original source, which says
// ndVector<T*>: the out-of-line parts are the instantiation for void*, which the linker had folded them all into.
#pragma once
#include "code/core/containers/vector.h"

template <class T> class FC4PtrVector : private ndVector<void*> {
public:
    __forceinline FC4PtrVector() {
        m_data = nullptr;
        *(uint64*)&m_properties = 0;
    }
    __forceinline ~FC4PtrVector() { ClearAndFree(); }
    using ndVector<void*>::Reserve;
    using ndVector<void*>::Size;
    __forceinline T*& operator[](uint64 i) { return (T*&)m_data[i]; }
    __forceinline void PushBack(T* value) {
        void** end = End();
        if (Size() + 1ull <= m_properties.GetCapacity())
            m_properties.m_size++;
        else
            end = MoreItems(end, 1);
        *end = value;
    }
    __forceinline void Append(T* value) { *MoreItems(End(), 1) = value; }  // where the original calls MoreItems always
    __forceinline void PopBack() { m_properties.m_size--; }
};
