// CMemMng: the engine's allocator. PC prototype signatures (the Xbox 360 build has extra tag parameters).
#pragma once
#include "fc4.h"

class CMemMng {
public:
    static void* NMalloc(uint32 iSize, uint32 uAlign);
    static void* NRealloc(void* pData, uint32 iSize, uint32 uAlign);
    static void NFree(void* pData);
    static uint32 NSize(void* pData);
    static void* FrameAlloc(unsigned int size);  // from the thread's frame heap, or the main heap without one
    static void FrameFree(void* pAdrs);          // frees a block of either heap
    static bool AddressInFrameAlloc(void* adrs);
    static bool AddressOnStack(void* adrs);
};

__forceinline void* operator new(uint64, void* p) noexcept { return p; }
