// CLockFreeListBase: a lock-free stack of blocks linked through a pointer inside each. Head, operation count and size
// change together with cmpxchg16b.
#pragma once
#include "fc4.h"

class CLockFreeListBase {
public:
    CLockFreeListBase(uint64 offsetOfNextElement);
    uint32 Push(unsigned char* element);  // the size after it
    uint32 PushRange(unsigned char* first, unsigned char* last, uint32 count);
    void* Pop(uint32* remaining);

    struct alignas(16) CLockFreeListData {
        void* m_head;
        uint32 m_opid;
        uint32 m_size;
        uint64 m_offsetOfNextElement;
    } m_data;
};
FC4_SIZE(CLockFreeListBase, 0x20);
