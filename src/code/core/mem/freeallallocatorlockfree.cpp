#include "code/core/mem/freeallallocatorlockfree.h"

extern "C" unsigned char _InterlockedCompareExchange128(long long volatile* destination, long long exchangeHigh,
                                                        long long exchangeLow, long long* comparandAndResult);
#pragma intrinsic(_InterlockedCompareExchange128)

// 180025870  code/core/mem/freeallallocatorlockfree.inl:4
CFreeAllAllocatorLockFreeRef::CFreeAllAllocatorLockFreeRef()
    : m_usedBankCount(nullptr), m_memory(nullptr), m_defaultAlignment(0), m_bankSize(0) {}

// 18002FC30  code/core/mem/freeallallocatorlockfree.inl:8
__attribute__((target("cx16"))) void* CFreeAllAllocatorLockFreeRef::Alloc(uint64 size, unsigned int alignment) {
    const uint64 mask = alignment - 1ull;
    for (;;) {
        FreeAllMemorySetup memory;
        __asm__ volatile("movdqu %1, %%xmm0; movdqa %%xmm0, %0" : "=m"(memory) : "m"(*m_memory) : "xmm0");  // in one read
        unsigned char* p = (unsigned char*)((uint64)(memory.m_currentMemory + mask) & ~mask);
        FreeAllMemorySetup next = {p + size, memory.m_memoryEnd};
        const bool newBank = next.m_currentMemory > memory.m_memoryEnd;
        unsigned char* bank = nullptr;
        if (newBank) {
            bank = (unsigned char*)m_pool.AcquireBank();
            p = (unsigned char*)((uint64)(bank + mask) & ~mask);
            next.m_currentMemory = p + size;  // not checked against the bank's end
            next.m_memoryEnd = bank + m_bankSize;
        }
        const bool changed = _InterlockedCompareExchange128((long long*)m_memory, (long long)next.m_memoryEnd,
                                                            (long long)next.m_currentMemory, (long long*)&memory);
        if (newBank) {
            if (changed) {
                m_usedBanks.PushBack((long long)bank);
                _InterlockedIncrement(m_usedBankCount);
            } else {
                m_pool.ReturnBank(bank);  // even above the most the pool should keep
            }
        }
        if (changed)
            return p;
    }
}

// 18001E8C0  code/core/mem/freeallallocatorlockfree.cpp:14
CFreeAllAllocatorLockFree::CFreeAllAllocatorLockFree(CFreeAllPool& pool, unsigned int defaultAlignment)
    : m_usedBanks(pool.m_maxBankCount + 16),
      m_usedBankCount(0),
      m_memory{nullptr, nullptr},
      m_pool(pool),
      m_maxUsedBankCount(pool.m_maxBankCount),
      m_defaultAlignment(defaultAlignment),
      m_bankSize(pool.m_bankSize) {}

// 180025850  code/core/mem/freeallallocatorlockfree.cpp:20
CFreeAllAllocatorLockFree::~CFreeAllAllocatorLockFree() { FreeAll(); }

// 1800220F0  code/core/mem/freeallallocatorlockfree.cpp:25
void CFreeAllAllocatorLockFree::FreeAll() {
    void* bank;
    while (m_usedBanks.PopFront(bank)) {
        _InterlockedDecrement(&m_usedBankCount);
        m_pool.ReleaseBank(bank);
    }
    m_memory.m_currentMemory = nullptr;
    m_memory.m_memoryEnd = nullptr;
}

// 180027CA0  code/core/mem/freeallallocatorlockfree.cpp:38
CFreeAllAllocatorLockFreeRef CFreeAllAllocatorLockFree::GetRef() {
    CFreeAllAllocatorLockFreeRef ref;
    ref.m_usedBanks = m_usedBanks.GetRef();
    ref.m_pool.m_freeBanks = &m_pool.m_freeBanks;
    ref.m_pool.m_freeBankCount = &m_pool.m_freeBankCount;
    ref.m_pool.m_allocatedBankCount = &m_pool.m_allocatedBankCount;
    ref.m_pool.m_bankSize = m_pool.m_bankSize;
    ref.m_pool.m_maxBankCount = m_pool.m_maxBankCount;
    ref.m_usedBankCount = &m_usedBankCount;
    ref.m_memory = &m_memory;
    ref.m_maxUsedBankCount = m_maxUsedBankCount;
    ref.m_defaultAlignment = m_defaultAlignment;
    ref.m_bankSize = m_bankSize;
    return ref;
}
