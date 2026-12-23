// The heap under CMemMng: Doug Lea's malloc 2.8 behind one lock.
#pragma once
#include "fc4.h"
#include "code/core/thread/critsection.h"

namespace MemMngLowLevelAlloc {
void Init();
void* MallocAligned(uint32 iSize, uint32 uAlign);
void Free(void* pData);
unsigned int MSize(void* pData);

extern CCritSection* dlCS;
}  // namespace MemMngLowLevelAlloc
