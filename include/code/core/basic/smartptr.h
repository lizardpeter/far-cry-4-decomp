// CSmartPtr and com_ptr, over the object's own reference count, and the counts themselves.
#pragma once
#include "code/core/mem/dunianew.h"

// Counts with interlocked instructions. The last reference deletes through the vtable.
class CRefCounted {
public:
    DUNIA_NEW

    __forceinline CRefCounted() : m_nRefCounter(0) {}
    virtual ~CRefCounted() {}

    uint32 m_nRefCounter;

protected:
    virtual void DeleteRefCounted();
};

class CAtomicRefCounted : public CRefCounted {
public:
    __forceinline void AddRef() { __atomic_add_fetch(&m_nRefCounter, 1, __ATOMIC_SEQ_CST); }
    __forceinline void Release() {
        if (__atomic_sub_fetch(&m_nRefCounter, 1, __ATOMIC_SEQ_CST) == 0)
            DeleteRefCounted();
    }
};
FC4_SIZE(CAtomicRefCounted, 0x10);

template <class T> class CSmartPtr {
public:
    __forceinline CSmartPtr() : p(nullptr) {}
    __forceinline CSmartPtr(T* object) : p(object) {
        if (p)
            p->AddRef();
    }
    __forceinline CSmartPtr(const CSmartPtr& other) : p(other.p) {
        if (p)
            p->AddRef();
    }
    __forceinline ~CSmartPtr() {
        if (p)
            p->Release();
    }
    __forceinline CSmartPtr& operator=(const CSmartPtr& other) { return *this = other.p; }
    __forceinline CSmartPtr& operator=(T* object) {
        if (object)
            object->AddRef();
        if (p)
            p->Release();
        p = object;
        return *this;
    }
    __forceinline T* operator->() const { return p; }
    __forceinline T* Get() const { return p; }
    __forceinline explicit operator bool() const { return p != nullptr; }
    __forceinline bool operator==(const CSmartPtr& other) const { return p == other.p; }
    __forceinline bool operator!=(const CSmartPtr& other) const { return p != other.p; }

private:
    T* p;
};
