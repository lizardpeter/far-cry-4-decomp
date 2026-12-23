#include "code/core/mem/freeallallocator.h"
#include "code/core/mem/memmng.h"
#include "fc4_win32.h"

// 18002F9D0  code/core/mem/freeallallocator.cpp:20
CFreeAllPool::CFreeAllPool(unsigned int bankSize, unsigned int initialBankCount, unsigned int maxBankCount,
                           const char* /*tag*/)
    : m_freeBanks(maxBankCount + 16),  // room for threads that release at the same time
      m_freeBankCount(initialBankCount),
      m_allocatedBankCount(initialBankCount),
      m_bankSize(bankSize),
      m_maxBankCount(maxBankCount) {
    for (unsigned int i = 0; i < initialBankCount; i++)
        m_freeBanks.PushBack(CMemMng::NMalloc(bankSize, 0));
}

// 180021EE0  code/core/mem/freeallallocator.cpp:35
CFreeAllPool::~CFreeAllPool() {
    void* bank;
    while (m_freeBanks.PopFront(bank))
        CMemMng::NFree(bank);
}

// 18002FA90  code/core/mem/freeallallocator.cpp:55
void* CFreeAllPool::AcquireBank() {
    void* bank;
    if (m_freeBanks.PopFront(bank)) {
        _InterlockedDecrement(&m_freeBankCount);
        return bank;
    }
    if ((uint32)m_allocatedBankCount != m_maxBankCount)
        _InterlockedIncrement(&m_allocatedBankCount);
    return CMemMng::NMalloc(m_bankSize, 0);
}

// code/core/mem/freeallallocator.cpp:100, inlined
__forceinline void CFreeAllPool::ReleaseBank(void* bank) {
    if (m_freeBankCount < (int)m_maxBankCount) {
        m_freeBanks.PushBack(bank);
        _InterlockedIncrement(&m_freeBankCount);
    } else {
        CMemMng::NFree(bank);
    }
}

// 180021FF0  code/core/mem/freeallallocator.cpp:116
void CFreeAllPool::DeleteFreeBanks(unsigned int nbrBanksToDelete) {
    unsigned int deleted = 0;
    do {  // 0 deletes one too
        void* bank;
        if (!m_freeBanks.PopFront(bank))
            return;
        _InterlockedDecrement(&m_freeBankCount);
        _InterlockedDecrement(&m_allocatedBankCount);
        CMemMng::NFree(bank);
    } while (++deleted < nbrBanksToDelete);
}

// 1800256E0  code/core/mem/freeallallocator.cpp:192
CFreeAllAllocator::CFreeAllAllocator(CFreeAllPool& pool, unsigned int defaultAlignment)
    : m_pool(pool),
      m_defaultAlignment(defaultAlignment),
      m_bankSize(pool.GetBankSize()),
      m_validateCount(0),
      m_currentMemory(nullptr),
      m_memoryEnd(nullptr) {}

// 18002FB30  code/core/mem/freeallallocator.cpp:199
void CFreeAllAllocator::Grow() {
    unsigned char* bank = (unsigned char*)m_pool.AcquireBank();
    m_usedBanks.PushBack(bank);
    m_currentMemory = bank;
    m_memoryEnd = bank + m_bankSize;
}

// 180025710  code/core/mem/freeallallocator.cpp:208
CFreeAllAllocator::~CFreeAllAllocator() {}

// 180025720  code/core/mem/freeallallocator.cpp:236
void CFreeAllAllocator::FreeAll() {
    while (m_usedBanks.Size()) {
        m_pool.ReleaseBank(m_usedBanks[m_usedBanks.Size() - 1]);
        m_usedBanks.PopBack();
    }
    m_currentMemory = nullptr;
    m_memoryEnd = nullptr;
}
