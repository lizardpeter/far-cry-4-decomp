// CRefCounted: an intrusive reference count, not atomic.
#pragma once
#include "code/core/mem/dunianew.h"
#include "fc4.h"

class CRefCounted {
public:
    DUNIA_NEW

    __forceinline CRefCounted() : m_nRefCounter(0) {}
    __forceinline CRefCounted(const CRefCounted&) : m_nRefCounter(0) {}
    virtual __forceinline ~CRefCounted() {
        __asm__ volatile("" : : "r"(this) : "memory");  // clang leaves out the vtable store of an empty destructor
    }

    __forceinline void AddRef() { m_nRefCounter++; }
    __forceinline void Release() {
        if (--m_nRefCounter == 0)
            DeleteRefCounted();
    }
    __forceinline uint32 NumRefs() const { return m_nRefCounter; }

protected:
    virtual void DeleteRefCounted() { delete this; }

private:
    uint32 m_nRefCounter;
};
FC4_SIZE(CRefCounted, 0x10);
