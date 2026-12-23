// CLockFreeQueueWord: a bounded lock-free queue of 8-byte values.
#pragma once
#include "fc4.h"

class CLockFreeQueueWord {
public:
    CLockFreeQueueWord(uint32 queueSize);
    ~CLockFreeQueueWord();
    void PushBack(long long elem);  // waits for room
    bool TryPushBack(long long elem);
    bool PopFront(long long& value);

    volatile uint32 m_write;  // our member names
    volatile uint32 m_read;
    void* m_elements;
    uint32 m_size;
};
FC4_SIZE(CLockFreeQueueWord, 0x18);

template <class T> class CLockFreeQueue;
template <class T> class CLockFreeQueue<T*> : public CLockFreeQueueWord {
public:
    __forceinline explicit CLockFreeQueue(uint32 queueSize) : CLockFreeQueueWord(queueSize) {}
    __forceinline void PushBack(T* elem) { CLockFreeQueueWord::PushBack((long long)elem); }
    __forceinline bool PopFront(T*& value) { return CLockFreeQueueWord::PopFront((long long&)value); }
};
