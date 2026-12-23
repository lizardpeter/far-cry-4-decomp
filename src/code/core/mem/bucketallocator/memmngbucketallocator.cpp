#include "code/core/mem/bucketallocator/memmngbucketallocator.h"
#include "code/core/thread/critsection.h"
#include "fc4_ptrvector.h"
#include "fc4_win32.h"

__forceinline void* operator new(uint64, void* place) { return place; }

using FreePages = FC4PtrVector<unsigned char>;

MemBucketPageInfo ms_PageMapping[MemMngBucketAllocator::kPageCount];

// One 64 KB page: its place in its bucket's queue while it has free blocks, and the list of those.
class MemBucketPage : public IPLFNode {
public:
    __forceinline MemBucketPage() : m_freeList(0) {}

    __forceinline static MemBucketPage* GetPage(void* ptr) {
        uint64 index = ((char*)ptr - (char*)MemMngBucketAllocator::m_startMem) / MemMngBucketAllocator::kPageSize;
        return (MemBucketPage*)s_bucketPageStorage + index;
    }
    __forceinline static unsigned char* GetPageMem(MemBucketPage* page) {
        return (unsigned char*)MemMngBucketAllocator::m_startMem +
               GetPageIndex(page) * (long long)MemMngBucketAllocator::kPageSize;
    }
    __forceinline static long long GetPageIndex(MemBucketPage* page) {
        return page - (MemBucketPage*)s_bucketPageStorage;
    }
    __forceinline static uint32 GetPageCapacity(MemBucketPage* page) { return s_pageCapacity[GetPageIndex(page)]; }
    __forceinline static void SetPageCapacity(MemBucketPage* page, uint32 capacity) {
        s_pageCapacity[GetPageIndex(page)] = (unsigned short)capacity;
    }

    CLockFreeListBase m_freeList;

private:
    friend class MemMngBucketAllocator;
    static unsigned char s_bucketPageStorage[];
    static unsigned short s_pageCapacity[];
};
FC4_SIZE(MemBucketPage, 0x30);

// One block size: its pages that have free blocks, and one empty page kept to be used again.
class MemBucket {
public:
    __forceinline MemBucket() : m_cachedPage(nullptr) {}

    __forceinline static MemBucket& GetBucket(uint64 index) { return ((MemBucket*)s_bucketStorage)[index]; }
    __forceinline MemBucketPage* PopPage() { return static_cast<MemBucketPage*>(m_pageQueue.PopFront()); }
    __forceinline void PushPage(MemBucketPage* page) { m_pageQueue.PushBack(page); }
    __forceinline void* SwapCachedPage(void* page) { return _InterlockedExchangePointer(&m_cachedPage, page); }

    IPLFQueue m_pageQueue;
    void* volatile m_cachedPage;

private:
    friend class MemMngBucketAllocator;
    static unsigned char s_bucketStorage[];
};
FC4_OFFSET(MemBucket, m_cachedPage, 0xC0);
FC4_SIZE(MemBucket, 0x100);

const uint32 MemMngBucketAllocator::BucketSizeList[] = {8,    0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70,
                                                        0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0x100};
enum { kBucketCount = 16 };
unsigned char MemMngBucketAllocator::BucketSizeListLookUp[0x100 / 4];  // from (size - 1) / 4 to a bucket
bool MemMngBucketAllocator::s_initialized;
void* MemMngBucketAllocator::m_startMem;
void* MemMngBucketAllocator::m_endMem;
alignas(16) unsigned char MemMngBucketAllocator::s_freePagesStorage[sizeof(FreePages)];
alignas(16) unsigned char MemMngBucketAllocator::s_freePagesLockStorage[sizeof(CCritSection)];
alignas(64) unsigned char MemBucket::s_bucketStorage[kBucketCount * sizeof(MemBucket)];
alignas(64) unsigned char MemBucketPage::s_bucketPageStorage[MemMngBucketAllocator::kPageCount * sizeof(MemBucketPage)];
unsigned short MemBucketPage::s_pageCapacity[MemMngBucketAllocator::kPageCount];

__forceinline FreePages& GetFreePages(unsigned char* storage) { return *(FreePages*)storage; }  // our name

// code/core/mem/bucketallocator/memmngbucketallocator.cpp:355, inlined
__forceinline void MemMngBucketAllocator::InitFastLookupTable() {
    unsigned char bucket = 0;
    for (uint32 size = 4; size <= 0x100; size += 4) {
        BucketSizeListLookUp[(size - 1) >> 2] = bucket;
        if (size == BucketSizeList[bucket])
            bucket++;
    }
}

// 180027930  code/core/mem/bucketallocator/memmngbucketallocator.cpp:262
void MemMngBucketAllocator::Init() {
    InitFastLookupTable();
    unsigned char* page = (unsigned char*)VirtualAlloc(nullptr, kPageCount * kPageSize, kMemReserve, kPageReadWrite);
    m_startMem = page;
    m_endMem = page + kPageCount * kPageSize;

    FreePages& freePages = *new (s_freePagesStorage) FreePages;
    freePages.Reserve(kPageCount);
    for (uint64 i = 0; i < kPageCount; i++) {
        freePages.PushBack(page);
        page += kPageSize;
    }
    new (s_freePagesLockStorage) CCritSection;

    memset(ms_PageMapping, MemBucketPageInfo::BUCKET_INVALID, sizeof(ms_PageMapping));
    for (uint64 i = 0; i < kPageCount; i++)
        new ((MemBucketPage*)MemBucketPage::s_bucketPageStorage + i) MemBucketPage;
    for (uint64 i = 0; i < kBucketCount; i++)
        new (&MemBucket::GetBucket(i)) MemBucket;
    s_initialized = true;
}

// 18002A650  code/core/mem/bucketallocator/memmngbucketallocator.cpp:376
void* MemMngBucketAllocator::Alloc(uint64 size, uint64 /*uAlign*/) {
    unsigned char bucketIdx = BucketSizeListLookUp[(size - 1) >> 2];
    MemBucket& bucket = MemBucket::GetBucket(bucketIdx);

    MemBucketPage* page;
    while ((page = bucket.PopPage()) != nullptr) {
        if (page->m_freeList.m_data.m_size != MemBucketPage::GetPageCapacity(page))
            break;
        FreePage(MemBucketPage::GetPageMem(page));  // wholly free
    }
    if (!page) {
        unsigned char* pageMem = AllocPage(bucketIdx);
        if (!pageMem)
            return nullptr;
        page = MemBucketPage::GetPage(pageMem);
    }

    uint32 remaining;
    void* ptr = page->m_freeList.Pop(&remaining);
    if (remaining)
        bucket.PushPage(page);
    return ptr;
}

// 180025600  code/core/mem/bucketallocator/memmngbucketallocator.cpp:502
unsigned char* MemMngBucketAllocator::AllocPage(uint64 bucketIdx) {
    unsigned char* pageMem = (unsigned char*)MemBucket::GetBucket(bucketIdx).SwapCachedPage(nullptr);
    if (pageMem)
        return pageMem;

    CCritSection& lock = *(CCritSection*)s_freePagesLockStorage;
    lock.Lock();
    FreePages& freePages = GetFreePages(s_freePagesStorage);
    if (freePages.Size()) {
        pageMem = freePages[freePages.Size() - 1];
        freePages.PopBack();
        VirtualAlloc(pageMem, kPageSize, kMemCommit, kPageReadWrite);
    }
    lock.Unlock();
    if (!pageMem)
        return nullptr;

    GetPageInfo(pageMem)->bucketIdx = (unsigned char)bucketIdx;
    AddPage(pageMem, (unsigned char)bucketIdx);
    return pageMem;
}

// 18001D2B0  code/core/mem/bucketallocator/memmngbucketallocator.cpp:597
void MemMngBucketAllocator::AddPage(unsigned char* pageMem, unsigned char bucketIdx) {
    uint32 size = BucketSizeList[bucketIdx];
    uint32 capacity = kPageSize / size;

    unsigned char* first = nullptr;
    unsigned char* last = nullptr;
    for (uint32 offset = 0; offset + size <= kPageSize; offset += size) {
        unsigned char* block = pageMem + offset;
        if (!first)
            first = block;
        else
            *(unsigned char**)last = block;
        last = block;
    }
    *(unsigned char**)last = nullptr;

    MemBucketPage* page = new (MemBucketPage::GetPage(pageMem)) MemBucketPage;
    page->m_freeList.PushRange(first, last, capacity);
    MemBucketPage::SetPageCapacity(page, capacity);
}

// 180027B50  code/core/mem/bucketallocator/memmngbucketallocator.cpp:692
void MemMngBucketAllocator::FreePage(unsigned char* pageMem) {
    MemBucket& bucket = MemBucket::GetBucket(GetBucketIndexFromAllocation(pageMem));
    unsigned char* old = (unsigned char*)bucket.SwapCachedPage(pageMem);
    if (!old)
        return;
    GetPageInfo(old)->bucketIdx = MemBucketPageInfo::BUCKET_INVALID;
    VirtualFree(old, kPageSize, kMemDecommit);

    CCritSection& lock = *(CCritSection*)s_freePagesLockStorage;
    lock.Lock();
    GetFreePages(s_freePagesStorage).PushBack(old);
    lock.Unlock();
}

// 18001D3B0  code/core/mem/bucketallocator/memmngbucketallocator.cpp:934
void MemMngBucketAllocator::Free(void* ptr) {
    unsigned char bucketIdx = GetBucketIndexFromAllocation(ptr);
    MemBucketPage* page = MemBucketPage::GetPage(ptr);
    if (page->m_freeList.Push((unsigned char*)ptr) == 1)  // it was full, so in no queue
        MemBucket::GetBucket(bucketIdx).PushPage(page);
}
