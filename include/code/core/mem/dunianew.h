// The class-level operator new and delete the original's classes declare with a macro: the engine's allocator.
#pragma once
#include "code/core/mem/memmng.h"

#ifndef __PLACEMENT_NEW_INLINE
#define __PLACEMENT_NEW_INLINE
__forceinline void* operator new(decltype(sizeof(0)), void* where) { return where; }
#endif

#define DUNIA_NEW                                                                                                      \
    static __forceinline void* operator new(decltype(sizeof(0)) size) { return CMemMng::NMalloc((uint32)size, 0); }    \
    static __forceinline void* operator new(decltype(sizeof(0)), void* where) { return where; }                        \
    static __forceinline void* operator new[](decltype(sizeof(0)) size) { return CMemMng::NMalloc((uint32)size, 0); }  \
    static __forceinline void operator delete(void* p) { CMemMng::NFree(p); }                                          \
    static __forceinline void operator delete[](void* p) { CMemMng::NFree(p); }                                        \
    static __forceinline void operator delete(void*, void*) {}
