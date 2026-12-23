// MemMngBucketAllocator: blocks of 8 to 256 bytes in 16 sizes, out of 64 KB pages of a 256 MB range reserved at start.
#pragma once
#include "fc4.h"
#include "code/core/containers/iplfqueue.h"
#include "code/core/containers/lockfreelist.h"

// The size a page of the bucket range serves.
class MemBucketPageInfo {
public:
    enum { BUCKET_INVALID = 0xFF };
    unsigned char bucketIdx;
};

extern MemBucketPageInfo ms_PageMapping[0x1000] __asm__("ms_PageMapping");  // a file static of the original

class MemMngBucketAllocator {
public:
    static void Init();
    static void* Alloc(uint64 size, uint64 uAlign);  // size already rounded up to a multiple of uAlign
    static void Free(void* ptr);

    enum : uint64 { kPageSize = 0x10000, kPageCount = 0x1000 };  // our names

    __forceinline static bool IsSupportedSize(uint32 size) { return size <= 0x100; }
    __forceinline static bool IsBucketAddress(void* ptr) {
        MemBucketPageInfo* info = GetPageInfo(ptr);
        return info && info->bucketIdx != MemBucketPageInfo::BUCKET_INVALID;
    }
    __forceinline static uint32 MSize(void* ptr) { return BucketSizeList[GetBucketIndexFromAllocation(ptr)]; }

    friend class ndVectorHelper;

private:
    friend class MemBucketPage;

    static unsigned char* AllocPage(uint64 bucketIdx);
    static void AddPage(unsigned char* pageMem, unsigned char bucketIdx);
    static void FreePage(unsigned char* pageMem);
    static void InitFastLookupTable();

    __forceinline static MemBucketPageInfo* GetPageInfo(void* ptr) {
        if (ptr < m_startMem || ptr >= m_endMem)
            return nullptr;
        return ms_PageMapping + (int)(((char*)ptr - (char*)m_startMem) / kPageSize);
    }
    __forceinline static unsigned char GetBucketIndexFromAllocation(void* ptr) {
        MemBucketPageInfo* info = GetPageInfo(ptr);
        return info ? info->bucketIdx : (unsigned char)MemBucketPageInfo::BUCKET_INVALID;
    }

    static bool s_initialized;
    static void* m_startMem;
    static void* m_endMem;
    static unsigned char BucketSizeListLookUp[];
    static const uint32 BucketSizeList[];
    static unsigned char s_freePagesStorage[];      // an ndVector<unsigned char*>: the pages not committed
    static unsigned char s_freePagesLockStorage[];  // a CCritSection
};
