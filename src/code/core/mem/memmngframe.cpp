#include "code/core/mem/memmng.h"
#include "code/core/mem/bucketallocator/memmngbucketallocator.h"
#include "fc4_tls.h"

// In front of every block of a frame heap, 16 bytes apart from its data.
struct FrameAllocHeader {
    uint32 nSize;
    uint32 bFree;
    FrameAllocHeader* m_next;
    FrameAllocHeader* m_prev;
};
enum { kFrameHeaderSize = 0x20, kFrameHeapStep = 0x2000 };  // our names
FC4_OFFSET(FrameAllocHeader, m_prev, 0x10);

// One thread's frame heap: a buffer allocated from front to back and emptied by NewFrame.
class CMemFrameHeap {
public:
    void CreateHeapBuffer(uint32 size);
    void NewFrame(uint32 size);
    void* Alloc(uint32 iSize);
    void Free(void* pAdrs);
    void* ReallocInMainHeap(void* pAdrs);
    static CMemFrameHeap* CreateHeap();
    static void DeInit();

    __forceinline bool AddressInFrameAlloc(void* adrs) const {
        return m_aFrameAllocRAM && adrs >= m_aFrameAllocRAM && adrs < m_aFrameAllocRAM + m_heapSize;
    }
    __forceinline void SetFrameAllocatorState(bool enabled) { m_heapIsActive = enabled; }

    FC4_THREAD(CMemFrameHeap*, m_threadHeap, 0x10)

    static bool m_inited;

private:
    __forceinline static FrameAllocHeader* GetHeader(void* pAdrs) {  // our name
        return (FrameAllocHeader*)((char*)pAdrs - kFrameHeaderSize);
    }
    // Gives back the blocks at the end of the heap that were freed.
    __forceinline void RemoveFreeInHead() {
        FrameAllocHeader* head = (FrameAllocHeader*)m_pCurFrameAlloc;
        while (head->m_prev && head->m_prev->bFree)
            head = head->m_prev;
        m_pCurFrameAlloc = (char*)head;
    }

    CMemFrameHeap* m_next;
    uint32 m_heapFull : 1;  // an allocation didn't fit in this frame
    uint32 m_heapIsActive : 1;
    uint32 m_heapSize : 30;
    char* m_maxUsedAddr;
    char* m_aFrameAllocRAM;
    char* m_pCurFrameAlloc;

    static CMemFrameHeap* m_heap;  // every thread's
    static CCritSection m_critFrame;
};
FC4_SIZE(CMemFrameHeap, 0x28);

bool CMemFrameHeap::m_inited;
CMemFrameHeap* CMemFrameHeap::m_heap;
CCritSection CMemFrameHeap::m_critFrame;

// 18002FD50  code/core/mem/memmngframe.cpp:83
void CMemFrameHeap::CreateHeapBuffer(uint32 size) {
    CMemMng::NFree(m_aFrameAllocRAM);
    m_aFrameAllocRAM = (char*)CMemMng::NMalloc(size + 1, 0);
    m_pCurFrameAlloc = m_aFrameAllocRAM;
    m_heapSize = size;
}

// 18002FE30  code/core/mem/memmngframe.cpp:93
void CMemFrameHeap::NewFrame(uint32 size) {
    if (!m_aFrameAllocRAM)
        CreateHeapBuffer(size);
    m_pCurFrameAlloc = m_aFrameAllocRAM;
    if (m_maxUsedAddr) {
        uint64 peak = m_maxUsedAddr - m_aFrameAllocRAM;
        if (peak + kFrameHeapStep > m_heapSize && m_heapFull)
            CreateHeapBuffer(m_heapSize + kFrameHeapStep);
        else if (peak + 2 * kFrameHeapStep < m_heapSize && !m_heapFull)
            CreateHeapBuffer(m_heapSize - kFrameHeapStep);
        m_maxUsedAddr = m_aFrameAllocRAM;
    }
    m_heapFull = 0;
    ((FrameAllocHeader*)m_pCurFrameAlloc)->m_prev = nullptr;
}

// 18002FEC0  code/core/mem/memmngframe.cpp:138
void* CMemFrameHeap::ReallocInMainHeap(void* pAdrs) {
    FrameAllocHeader* header = GetHeader(pAdrs);
    uint32 size = header->nSize;
    void* p = CMemMng::NMalloc(size, 0);
    memcpy(p, pAdrs, size);
    header->bFree = 1;
    RemoveFreeInHead();
    return p;
}

// 1800258B0  code/core/mem/memmngframe.cpp:217
void CMemFrameHeap::DeInit() {
    while (CMemFrameHeap* heap = m_heap) {
        m_heap = heap->m_next;
        CMemMng::NFree(heap->m_aFrameAllocRAM);
        CMemMng::NFree(heap);
    }
    m_inited = false;
}

// 18002FFA0  code/core/mem/memmngframe.cpp:258
CMemFrameHeap* CMemFrameHeap::CreateHeap() {
    m_critFrame.Lock();
    CMemFrameHeap* heap = (CMemFrameHeap*)CMemMng::NMalloc(sizeof(CMemFrameHeap), 0);
    heap->m_heapFull = 0;
    heap->m_heapIsActive = 1;
    heap->m_heapSize = 0;
    heap->m_maxUsedAddr = nullptr;
    heap->m_aFrameAllocRAM = nullptr;
    heap->m_pCurFrameAlloc = nullptr;
    heap->m_next = m_heap;
    m_heap = heap;
    m_critFrame.Unlock();
    return heap;
}

// 180030030  code/core/mem/memmngframe.cpp:294
void* CMemFrameHeap::Alloc(uint32 iSize) {
    iSize = (iSize + 15) & ~15u;
    if (m_heapIsActive) {
        // iSize is compared as signed here: 2 GB or more passes the test
        if (m_aFrameAllocRAM && m_pCurFrameAlloc + kFrameHeaderSize + (int)iSize < m_aFrameAllocRAM + m_heapSize) {
            FrameAllocHeader* header = (FrameAllocHeader*)m_pCurFrameAlloc;
            header->nSize = iSize;
            header->bFree = 0;
            char* p = m_pCurFrameAlloc + kFrameHeaderSize;
            m_pCurFrameAlloc = p + iSize;
            ((FrameAllocHeader*)m_pCurFrameAlloc)->m_prev = header;
            header->m_next = (FrameAllocHeader*)m_pCurFrameAlloc;
            if (m_pCurFrameAlloc > m_maxUsedAddr)
                m_maxUsedAddr = m_pCurFrameAlloc;
            return p;
        }
        m_heapFull = 1;
    }
    return CMemMng::NMalloc(iSize, 0);
}

// 180022410  code/core/mem/memmngframe.cpp:346
void CMemFrameHeap::Free(void* pAdrs) {
    if (AddressInFrameAlloc(pAdrs)) {
        GetHeader(pAdrs)->bFree = 1;
        RemoveFreeInHead();
        return;
    }
    // Another thread's block is only marked: its owner takes it back when it frees one itself, or at its next frame.
    for (CMemFrameHeap* heap = m_heap; heap; heap = heap->m_next) {
        if (heap != this && heap->AddressInFrameAlloc(pAdrs)) {
            GetHeader(pAdrs)->bFree = 1;
            return;
        }
    }
    CMemMngPrivate::DoFree(pAdrs);
}

// 18001D4E0  code/core/mem/memmngframe.cpp:387
bool CMemMng::InitFrameAlloc() {
    CMemFrameHeap::m_inited = true;
    return true;
}

// 180025A00  code/core/mem/memmngframe.cpp:393
void CMemMng::DeInitFrameAlloc() { CMemFrameHeap::DeInit(); }

// 180034BD0  code/core/mem/memmngframe.cpp:402
void CMemMng::NewFrame(uint32 size) {
    CCritSection* lock = pcsMemMngFrame;
    lock->Lock();
    if (CMemFrameHeap::m_inited) {
        CMemFrameHeap*& heap = CMemFrameHeap::m_threadHeap();
        if (!heap)
            heap = CMemFrameHeap::CreateHeap();
        heap->NewFrame(size);
    }
    lock->Unlock();
}

// 180030120  code/core/mem/memmngframe.cpp:414
void* CMemMng::FrameAlloc(unsigned int iSize) {
    if (CMemFrameHeap* heap = CMemFrameHeap::m_threadHeap())
        return heap->Alloc(iSize);
    return NMalloc(iSize, 0);
}

// 18001D4F0  code/core/mem/memmngframe.cpp:423
void CMemMng::SetFrameAllocatorForCurrentThread(bool enabled) {
    if (CMemFrameHeap* heap = CMemFrameHeap::m_threadHeap())
        heap->SetFrameAllocatorState(enabled);
}

// 1800224B0  code/core/mem/memmngframe.cpp:452
void CMemMng::FrameFree(void* pAdrs) {
    if (CMemFrameHeap* heap = CMemFrameHeap::m_threadHeap())
        heap->Free(pAdrs);
    else
        NFree(pAdrs);
}

// 18001E9E0  code/core/mem/memmngframe.cpp:465
bool CMemMng::AddressOnStack(void* ptr) {
    const char* block = FC4_GS(const char*, 0x30);  // NT_TIB: StackBase, StackLimit
    return ptr >= *(void* const*)(block + 0x10) && ptr <= *(void* const*)(block + 8);
}

// 18001D530  code/core/mem/memmngframe.cpp:470
bool CMemMng::AddressInFrameAlloc(void* adrs) {
    CMemFrameHeap* heap = CMemFrameHeap::m_threadHeap();
    return heap && heap->AddressInFrameAlloc(adrs);
}

// 1800301C0  code/core/mem/memmngframe.cpp:477
void* CMemMng::ReallocInMainHeap(void* pData) {
    if (!AddressInFrameAlloc(pData))
        return pData;
    return CMemFrameHeap::m_threadHeap()->ReallocInMainHeap(pData);
}
