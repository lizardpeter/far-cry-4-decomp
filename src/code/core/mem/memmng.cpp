#include "code/core/mem/memmng.h"
#include "code/core/mem/bucketallocator/memmngbucketallocator.h"
#include "code/platforms/win32/core/mem/memmngprivateplatform.h"
#include "external/gear/core/runtimeconfig.h"

namespace MemMngDebug {
uint64 GetTotalSystemMemory();
uint64 GetCurrentSystemMemoryUsage();
}

CMemMng::MemCounts* g_MemUsageStat;
CCritSection* CMemMng::pcsMemMng;
CCritSection* CMemMng::pcsMemMngBucket;
CCritSection* CMemMng::pcsMemMngFrame;
bool CMemMng::m_bInitialized;
Gear::ExternalAllocator g_gearAllocator;

// 18001D470  code/core/mem/memmng.cpp:30
void* gearMalloc(uint64 size, uint64 alignment) { return CMemMng::NMalloc((uint32)size, (uint32)alignment); }

// 1800258A0  code/core/mem/memmng.cpp:36
void* gearRealloc(void* p, uint64 size, uint64 alignment) {
    return CMemMng::NRealloc(p, (uint32)size, (uint32)alignment);
}

// 18001E920  code/core/mem/memmng.cpp:43
void gearFree(void* p) { CMemMng::NFree(p); }

// 1800238B0  code/core/mem/memmng.h:66
CMemMng::MemCounts::MemCounts()
    : BucketNumAlloc(0), BucketNumFree(0), PhysNumAlloc(0), PhysNumFree(0), MallocNumAlloc(0), MallocNumFree(0) {}

namespace {
struct AutoShutdownMemMng {  // our name for the class of autoShutdownMemMng; its destructor does nothing
    ~AutoShutdownMemMng() {}
};
}  // namespace

// 180027D60  code/core/mem/memmng.cpp:166
void CMemMng::Init() {
    if (m_bInitialized)
        return;
    static AutoShutdownMemMng autoShutdownMemMng;
    g_gearAllocator.m_extmalloc = gearMalloc;
    g_gearAllocator.m_extrealloc = gearRealloc;
    g_gearAllocator.m_extfree = gearFree;
    Gear::RunTimeConfig::Set().MEMSINGLEALLOCATOR_INSTANCE = &g_gearAllocator;
    m_bInitialized = true;

    static MemCounts counters;
    g_MemUsageStat = &counters;
    g_MemUsageStat->SystemUsageAtInit = MemMngDebug::GetCurrentSystemMemoryUsage();
    g_MemUsageStat->TotalMemoryOnPlatform = MemMngDebug::GetTotalSystemMemory();
    g_MemUsageStat->IdealMaxPS3RAM = 0;

    static CCritSection csMemMng;
    pcsMemMng = &csMemMng;
    static CCritSection csMemMngBucket;
    pcsMemMngBucket = &csMemMngBucket;
    static CCritSection csMemMngFrame;
    pcsMemMngFrame = &csMemMngFrame;

    MemMngLowLevelAlloc::Init();
    MemMngBucketAllocator::Init();
}

// 180022300  code/core/mem/memmng.cpp:259
void* CMemMng::NRealloc(void* pData, uint32 iSize, uint32 uAlign) {
    if (!m_bInitialized)
        Init();
    if (!iSize) {
        NFree(pData);
        return nullptr;
    }
    if (!pData)
        return NMalloc(iSize, uAlign);

    uint32 oldSize = NSize(pData);
    void* p = NMalloc(iSize, uAlign);
    if (p)
        memcpy(p, pData, iSize < oldSize ? iSize : oldSize);
    NFree(pData);
    return p;
}

// 18002A760  code/core/mem/memmng.cpp:329
void* CMemMng::NMalloc(uint32 iSize, uint32 uAlign) {
    if (!m_bInitialized)
        Init();
    if (!uAlign)
        uAlign = 1;
    if (iSize >= 16 && uAlign <= 16)
        uAlign = 16;
    iSize = (iSize + uAlign - 1) & ~(uAlign - 1);
    if (!iSize)
        return nullptr;
    if (MemMngBucketAllocator::IsSupportedSize(iSize)) {
        if (void* p = MemMngBucketAllocator::Alloc(iSize, uAlign))
            return p;
    }
    return MemMngLowLevelAlloc::MallocAligned(iSize, uAlign);
}

// 18001E920  code/core/mem/memmng.cpp:426
void CMemMng::NFree(void* pData) {
    if (!pData)
        return;
    if (MemMngBucketAllocator::IsBucketAddress(pData))
        MemMngBucketAllocator::Free(pData);
    else
        MemMngLowLevelAlloc::Free(pData);
}

// 18001E970  code/core/mem/memmng.cpp:486
uint32 CMemMng::NSize(void* pData) {
    if (!pData)
        return 0;
    if (MemMngBucketAllocator::IsBucketAddress(pData))
        return MemMngBucketAllocator::MSize(pData);
    return MemMngLowLevelAlloc::MSize(pData);
}

// 18005B310  code/core/mem/memmacros.h:94
void CMemMngPrivate::DoFree(void* ptr) { CMemMng::NFree(ptr); }
