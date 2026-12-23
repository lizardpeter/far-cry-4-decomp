// IPLFQueue: an intrusive lock-free queue. Its three nodes are on cache lines of their own.
#pragma once
#include "fc4.h"

class alignas(16) IPLFNode {
public:
    __forceinline IPLFNode() : m_counter(0), m_ptr(nullptr) {}

    uint64 m_counter;  // the top two bits are the sentinel's state
    IPLFNode* m_ptr;
};
FC4_SIZE(IPLFNode, 0x10);

class IPLFQueue {
public:
    IPLFQueue();
    IPLFNode* PopFront();
    void PushBack(IPLFNode* node);

    alignas(64) IPLFNode m_sentinel;
    alignas(64) IPLFNode m_head;
    alignas(64) IPLFNode m_tail;
};
FC4_SIZE(IPLFQueue, 0xC0);
