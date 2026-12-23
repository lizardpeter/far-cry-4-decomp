// CRefCounted
#pragma once
#include "code/core/mem/memmng.h"

class CRefCounted {
public:
    __forceinline CRefCounted() : m_nRefCounter(0) {}
    __forceinline virtual ~CRefCounted() {
        __asm__ volatile("");  // makes clang set the vtable pointer here, as the original does
    }
    __forceinline void operator delete(void* p) { CMemMng::NFree(p); }

protected:
    virtual void DeleteRefCounted();  // deletes it

    uint32 m_nRefCounter;
};
FC4_SIZE(CRefCounted, 0x10);
