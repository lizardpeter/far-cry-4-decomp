#include "code/core/mem/memmng.h"
#include "code/core/mem/bucketallocator/memmngbucketallocator.h"
#include "code/platforms/win32/core/mem/memmngprivateplatform.h"

// 18002A7E0  code/core/mem/memmngphysical.cpp:25
void* CMemMng::PhysicalAlloc(uint32 iSize, uint32 uAlign, uint32 /*dProtectionFlags*/, void* /*addr*/,
                             bool /*lowlevel*/, bool /*dieOnFailure*/) {
    return MemMngLowLevelAlloc::MallocAligned(iSize, uAlign);
}

// 18001D580  code/core/mem/memmngphysical.cpp:68
void CMemMng::PhysicalFree(void* pAdrs, bool lowlevel) {
    if (!lowlevel && MemMngBucketAllocator::IsBucketAddress(pAdrs))
        MemMngBucketAllocator::Free(pAdrs);
    else
        MemMngLowLevelAlloc::Free(pAdrs);
}
