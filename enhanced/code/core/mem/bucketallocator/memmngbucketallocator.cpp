#include "code/core/mem/bucketallocator/memmngbucketallocator.h"
#include "code/core/thread/critsection.h"
#include "fc4_ptrvector.h"
#include "fc4_win32.h"

// The game's own data, which its headers declare for the code that defines it.
#define GAME_DATA(type, name, decorated, ...) extern "C" __declspec(dllimport) type name __VA_ARGS__ __asm__(decorated)
GAME_DATA(char*, StartMem, "?m_startMem@MemMngBucketAllocator@@0PEAXEA");
GAME_DATA(MemBucketPageInfo, PageMapping, "ms_PageMapping", []);
GAME_DATA(char, FreePagesStorage, "?s_freePagesStorage@MemMngBucketAllocator@@0PAEA", []);
GAME_DATA(char, FreePagesLock, "?s_freePagesLockStorage@MemMngBucketAllocator@@0PAEA", []);

// One block size, of which only the empty page that it keeps is needed here.
struct Bucket {
    char unk_0[0xC0];
    void* volatile m_cachedPage;
    char unk_C8[0x38];

    unsigned char* SwapCachedPage(void* page) { return (unsigned char*)_InterlockedExchangePointer(&m_cachedPage, page); }
};
FC4_SIZE(Bucket, 0x100);
GAME_DATA(Bucket, Buckets, "?s_bucketStorage@MemBucket@@0PAEA", []);

using FreePages = FC4PtrVector<unsigned char>;
static __forceinline MemBucketPageInfo& PageInfo(unsigned char* page) {
    return PageMapping[((char*)page - StartMem) / (long long)MemMngBucketAllocator::kPageSize];
}

// Empty pages that Windows wasn't given back, for any block size. The game's lock on its free pages covers them.
static unsigned char* s_warmPages[64];  // 4 MB at most
static uint32 s_warmCount;

// P0120 (B0089). 180025600
// The original commits a page and decommits another whenever a size's use swings across the edge of a page: two system calls
// and 16 page faults each time, the commit with all sizes waiting at the lock.
unsigned char* MemMngBucketAllocator::AllocPage(uint64 bucketIdx) {
    unsigned char* pageMem = Buckets[bucketIdx].SwapCachedPage(nullptr);
    if (pageMem)
        return pageMem;

    CCritSection& lock = *(CCritSection*)FreePagesLock;
    FreePages& freePages = *(FreePages*)FreePagesStorage;
    bool isWarm = false;
    lock.Lock();
    if (s_warmCount) {
        pageMem = s_warmPages[--s_warmCount];
        isWarm = true;
    } else if (freePages.Size()) {
        pageMem = freePages[freePages.Size() - 1];
        freePages.PopBack();
    }
    lock.Unlock();
    if (!pageMem)
        return nullptr;
    if (!isWarm && !VirtualAlloc(pageMem, kPageSize, kMemCommit, kPageReadWrite)) {
        lock.Lock();
        freePages.PushBack(pageMem);
        lock.Unlock();
        return nullptr;  // as when there are no pages left: the block comes from the other heap
    }
    PageInfo(pageMem).bucketIdx = (unsigned char)bucketIdx;
    AddPage(pageMem, (unsigned char)bucketIdx);
    return pageMem;
}

// P0120 (B0089). 180027B50
void MemMngBucketAllocator::FreePage(unsigned char* pageMem) {
    unsigned char* old = Buckets[PageInfo(pageMem).bucketIdx].SwapCachedPage(pageMem);
    if (!old)
        return;
    PageInfo(old).bucketIdx = MemBucketPageInfo::BUCKET_INVALID;

    CCritSection& lock = *(CCritSection*)FreePagesLock;
    lock.Lock();
    bool isKept = s_warmCount < sizeof(s_warmPages) / sizeof(s_warmPages[0]);
    if (isKept)
        s_warmPages[s_warmCount++] = old;
    lock.Unlock();
    if (isKept)
        return;
    VirtualFree(old, kPageSize, kMemDecommit);
    lock.Lock();
    (*(FreePages*)FreePagesStorage).PushBack(old);
    lock.Unlock();
}
