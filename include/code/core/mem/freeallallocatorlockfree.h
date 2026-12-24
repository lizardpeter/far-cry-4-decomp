// CFreeAllAllocatorLockFree: CFreeAllAllocator for several threads at once.
#pragma once
#include "code/core/mem/freeallallocator.h"

struct alignas(16) FreeAllMemorySetup {
    unsigned char* m_currentMemory;
    unsigned char* m_memoryEnd;
};

class CFreeAllPoolRef {
public:
    __forceinline CFreeAllPoolRef() : m_freeBankCount(nullptr), m_allocatedBankCount(nullptr), m_bankSize(0), m_maxBankCount(0) {}
    void* AcquireBank();
    __forceinline void ReturnBank(void* bank) {  // our name
        m_freeBanks->PushBack(bank);
        _InterlockedIncrement(m_freeBankCount);
    }

    CLockFreeQueue<void*>* m_freeBanks;
    volatile long* m_freeBankCount;
    volatile long* m_allocatedBankCount;
    uint32 m_bankSize;
    uint32 m_maxBankCount;
};
FC4_SIZE(CFreeAllPoolRef, 0x20);

class CFreeAllAllocatorLockFreeRef {
public:
    CFreeAllAllocatorLockFreeRef();
    void* Alloc(uint64 size, unsigned int alignment);

private:
    friend class CFreeAllAllocatorLockFree;
    friend struct FreeAllLockFreeOffsets;
    CLockFreeQueueWordRef m_usedBanks;
    CFreeAllPoolRef m_pool;
    volatile long* m_usedBankCount;
    FreeAllMemorySetup* m_memory;
    uint32 m_maxUsedBankCount;
    uint32 m_defaultAlignment;
    uint32 m_bankSize;
};
FC4_SIZE(CFreeAllAllocatorLockFreeRef, 0x60);

class CFreeAllAllocatorLockFree {
public:
    CFreeAllAllocatorLockFree(CFreeAllPool& pool, unsigned int defaultAlignment);
    ~CFreeAllAllocatorLockFree();
    void FreeAll();  // no thread may be allocating
    CFreeAllAllocatorLockFreeRef GetRef();

private:
    friend struct FreeAllLockFreeOffsets;
    CLockFreeQueue<void*> m_usedBanks;
    alignas(16) volatile long m_usedBankCount;
    FreeAllMemorySetup m_memory;
    CFreeAllPool& m_pool;
    uint32 m_maxUsedBankCount;
    uint32 m_defaultAlignment;
    uint32 m_bankSize;
};
struct FreeAllLockFreeOffsets {
    FC4_OFFSET(CFreeAllAllocatorLockFree, m_usedBankCount, 0x20);
    FC4_OFFSET(CFreeAllAllocatorLockFree, m_memory, 0x30);
    FC4_OFFSET(CFreeAllAllocatorLockFree, m_bankSize, 0x50);
    FC4_OFFSET(CFreeAllAllocatorLockFreeRef, m_bankSize, 0x58);
};
