// OnlineCore/src/Core/FixedSizeMemoryPool.h: blocks of one size, kept for reuse.
#pragma once
#include "fc4.h"

void* __cdecl EalMemAlloc(unsigned long size, unsigned long align, unsigned long flags, int tag);
namespace CMemMngPrivate {
void __cdecl DoFree(void* p);
}

namespace rdv {
const int c_iMemoryTag = 0x41500000;  // our name: every allocation of the library has it

template <unsigned int uiSize, unsigned int uiCount> class FixedSizeMemoryPool {
public:
    void* Allocate();
    void Free(void* p);
};
}  // namespace rdv
