// CMemMng: the engine's allocator. PC prototype signatures (the Xbox 360 build has extra tag parameters).
#pragma once
#include "fc4.h"
#include "code/core/thread/critsection.h"

class CMemMng {
public:
    struct EnsureDuniaNew {};

    // Memory statistics: the PC build sets them up and nothing updates them.
    struct MemCounts {
        struct CountDetail {
            __forceinline CountDetail() : current(0), asked(0), peak(0) {}
            uint64 current;
            uint64 asked;
            uint64 peak;
            CCritSection lock;
        };

        MemCounts();
        CountDetail counts[17];  // our name: one member each in the original, of which the Xbox 360 build has 18
        uint64 TotalMemoryOnPlatform;
        uint64 SystemUsageAtInit;
        uint64 IdealMaxPS3RAM;
        long long BucketNumAlloc;
        long long BucketNumFree;
        long long PhysNumAlloc;
        long long PhysNumFree;
        long long MallocNumAlloc;
        long long MallocNumFree;
    };

    static void Init();
    static void* NMalloc(uint32 iSize, uint32 uAlign);
    static void* NRealloc(void* pData, uint32 iSize, uint32 uAlign);
    static void NFree(void* pData);
    static uint32 NSize(void* pData);

    static bool InitFrameAlloc();
    static void DeInitFrameAlloc();
    static void NewFrame(uint32 size);           // empties the thread's frame heap, and makes it the first time
    static void* FrameAlloc(unsigned int size);  // from the thread's frame heap, or the main heap without one
    static void FrameFree(void* pAdrs);          // frees a block of either heap
    static void SetFrameAllocatorForCurrentThread(bool enabled);
    static bool AddressInFrameAlloc(void* adrs);
    static bool AddressOnStack(void* adrs);
    static void* ReallocInMainHeap(void* pData);  // moves a frame block to the main heap, leaves any other

    static void* PhysicalAlloc(uint32 iSize, uint32 uAlign, uint32 dProtectionFlags, void* addr, bool lowlevel,
                               bool dieOnFailure);
    static void PhysicalFree(void* pAdrs, bool lowlevel);

    static bool RegisterOutOfMemCallBack(void (*pOOM)(unsigned int, const char*), bool last);

    static CCritSection* pcsMemMng;
    static CCritSection* pcsMemMngBucket;
    static CCritSection* pcsMemMngFrame;

private:
    static bool m_bInitialized;
};
FC4_SIZE(CMemMng::MemCounts::CountDetail, 0x48);
FC4_OFFSET(CMemMng::MemCounts, TotalMemoryOnPlatform, 0x4C8);
FC4_SIZE(CMemMng::MemCounts, 0x510);

extern CMemMng::MemCounts* g_MemUsageStat;

namespace CMemMngPrivate {
void DoFree(void* ptr);
}
