// P0069. A block of another thread's frame heap is left alone (B0093). The original marked it free without a lock, while
// its owner might be reading the mark or starting a new frame, and once the frame was over wrote into whatever lay there
// by then. The mark only let the owner take the space back before the frame's end; now that waits for the end.
#include "code/core/mem/memmng.h"
#include "code/core/mem/bucketallocator/memmngbucketallocator.h"

extern "C" __declspec(dllimport) CCritSection* FrameLock __asm__("?pcsMemMngFrame@CMemMng@@2PEAVCCritSection@@EA");

struct FrameAllocHeader {
    uint32 nSize;
    uint32 bFree;
    FrameAllocHeader* m_next;
    FrameAllocHeader* m_prev;
};

class CMemFrameHeap {
public:
    void Free(void* pAdrs);

private:
    __forceinline bool AddressInFrameAlloc(void* adrs) const {
        return m_aFrameAllocRAM && adrs >= m_aFrameAllocRAM && adrs < m_aFrameAllocRAM + m_heapSize;
    }

    CMemFrameHeap* m_next;
    uint32 m_heapFull : 1;
    uint32 m_heapIsActive : 1;
    uint32 m_heapSize : 30;
    char* m_maxUsedAddr;
    char* m_aFrameAllocRAM;
    char* m_pCurFrameAlloc;

    FC4_EXTERN_MEMBER CMemFrameHeap* m_heap;  // every thread's
};
FC4_SIZE(CMemFrameHeap, 0x28);

void CMemFrameHeap::Free(void* pAdrs) {
    if (AddressInFrameAlloc(pAdrs)) {  // this thread's own: as the original
        ((FrameAllocHeader*)((char*)pAdrs - 0x20))->bFree = 1;
        FrameAllocHeader* head = (FrameAllocHeader*)m_pCurFrameAlloc;
        while (head->m_prev && head->m_prev->bFree)
            head = head->m_prev;
        m_pCurFrameAlloc = (char*)head;
        return;
    }
    // CMemMng::NewFrame holds this lock while a heap gets a new buffer, so an address and a size read here belong together.
    FrameLock->Lock();
    bool another = false;
    for (CMemFrameHeap* heap = m_heap; heap && !another; heap = heap->m_next)
        another = heap != this && heap->AddressInFrameAlloc(pAdrs);
    FrameLock->Unlock();
    if (!another)
        CMemMngPrivate::DoFree(pAdrs);
}
