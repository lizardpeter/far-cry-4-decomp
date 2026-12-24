// CFreeAllAllocator: hands out memory front to back from banks of one size, and gives them all back at once.
#pragma once
#include "code/core/containers/lockfreequeue.h"
#include "code/core/mem/memmng.h"
#include "fc4_win32.h"
#include "fc4_ptrvector.h"

// The banks, shared by the allocators of several threads.
class CFreeAllPool {
public:
    CFreeAllPool(unsigned int bankSize, unsigned int initialBankCount, unsigned int maxBankCount, const char* tag);
    ~CFreeAllPool();
    void* AcquireBank();
    __forceinline void ReleaseBank(void* bank) {
        if (m_freeBankCount < (int)m_maxBankCount) {
            m_freeBanks.PushBack(bank);
            _InterlockedIncrement(&m_freeBankCount);
        } else {
            CMemMng::NFree(bank);
        }
    }
    void DeleteFreeBanks(unsigned int nbrBanksToDelete);
    __forceinline uint32 GetBankSize() const { return m_bankSize; }

private:
    friend class CFreeAllAllocatorLockFree;
    CLockFreeQueue<void*> m_freeBanks;
    alignas(16) volatile long m_freeBankCount;
    alignas(16) volatile long m_allocatedBankCount;
    alignas(16) uint32 m_bankSize;
    uint32 m_maxBankCount;
};
FC4_SIZE(CFreeAllPool, 0x50);

class CFreeAllAllocator {
public:
    CFreeAllAllocator(CFreeAllPool& pool, unsigned int defaultAlignment);
    ~CFreeAllAllocator();
    void FreeAll();

    __forceinline uint32 GetDefaultAlignment() const { return m_defaultAlignment; }  // our name
    __forceinline int GetValidateCount() const { return m_validateCount; }  // our name: only ValidateBegin and ValidateEnd use it

private:
    void Grow();

    CFreeAllPool& m_pool;
    uint32 m_defaultAlignment;
    uint32 m_bankSize;
    int m_validateCount;
    FC4PtrVector<void> m_usedBanks;
    unsigned char* m_currentMemory;
    unsigned char* m_memoryEnd;
};
FC4_SIZE(CFreeAllAllocator, 0x38);
