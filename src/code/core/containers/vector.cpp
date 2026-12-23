#include "code/core/containers/vector.h"
#include "code/core/mem/memmng.h"

// 180002460  code/core/containers/vector.cpp:33
void* Memory::Copy(const void* first, const void* last, void* i) {
    uint64 n = (const char*)last - (const char*)first;
    memcpy(i, first, n);
    return (char*)i + n;
}

// 180002490  code/core/containers/vector.cpp:47
void* Memory::Copy(const void* first, uint64 n, void* i) {
    memcpy(i, first, n);
    return (char*)i + n;
}

// 1800024C0  code/core/containers/vector.cpp:58
void* Memory::Move(const void* first, const void* last, void* i) {
    uint64 n = (const char*)last - (const char*)first;
    memmove(i, first, n);
    return (char*)i + n;
}

// 180002500  code/core/containers/vector.cpp:68
void* Memory::Move(const void* first, uint64 n, void* i) {
    memmove(i, first, n);
    return (char*)i + n;
}

// 1814F19E0  code/core/containers/vector.cpp (folded with every empty function)
void ndVectorHelper::CallDestructRange(void*, void*) {}

// 180002530  code/core/containers/vector.cpp:483
void* ndVectorHelper::CallMoveToNewRange(void* first, void* last, void* i) { return Memory::Move(first, last, i); }

// 180002560  code/core/containers/vector.cpp:488  `i` is the end of the destination
void* ndVectorHelper::CallMoveToNewRangeBackward(void* first, void* last, void* i) {
    uint64 n = (char*)last - (char*)first;
    return Memory::Move(first, last, (char*)i - n);
}

// 180002530  code/core/containers/vector.cpp (folded with CallMoveToNewRange)
void* ndVectorHelper::CallMoveToRange(void* first, void* last, void* i) { return Memory::Move(first, last, i); }

// The bucket allocator's size classes: growth fills the block that would be allocated anyway.
class MemMngBucketAllocator {
    FC4_EXTERN_MEMBER const uint32 BucketSizeList[];
    FC4_EXTERN_MEMBER unsigned char BucketSizeListLookUp[];
    FC4_EXTERN_MEMBER bool s_initialized;
    friend class ndVectorHelper;
};

// 180004750  code/core/containers/vector.cpp:502
uint64 ndVectorHelper::CallExpandBy(uint64 count, uint64 n) {
    uint64 total = count + (count < 16 ? count / 2 : count * 3 / 8);
    if (total < count + n)
        total = count + n;
    if (total < 1)
        total = 1;
    uint64 bytes = m_size * total;
    if (!MemMngBucketAllocator::s_initialized || bytes > 0x100)
        return total;
    uint64 bucket = MemMngBucketAllocator::BucketSizeList[MemMngBucketAllocator::BucketSizeListLookUp[(bytes - 1) >> 2]];
    return bucket == bytes ? total : bucket / m_size;
}

static __forceinline void* Allocate(void* container, uint32 size, uint64 align) {
    return CMemMng::AddressOnStack(container) ? CMemMng::FrameAlloc(size) : CMemMng::NMalloc(size, (uint32)align);
}

// 1800066D0  code/core/containers/vector.cpp:529
unsigned char* ndVectorHelper::MoreItems(unsigned char* i, uint64 n, uint64 align) {
    unsigned char* data = *m_data;
    unsigned char* end = data + Properties().m_size * m_size;
    uint64 total = Properties().m_size + n;
    if (total <= Properties().GetCapacity()) {
        if (i != end)
            CallMoveToNewRangeBackward(i, end, end + m_size * n);
        Properties().m_size = (unsigned int)total;
        return i;
    }
    uint64 wanted = CallExpandBy(Properties().m_size, n);
    Properties().m_size = (unsigned int)total;
    uint32 capacity = Properties().SetCapacity((uint32)wanted);
    unsigned char* grown = (unsigned char*)Allocate(m_container, capacity * (uint32)m_size, align);
    if (grown == data) {
        if (i != end)
            CallMoveToNewRangeBackward(i, end, end + m_size * n);
    } else {
        if (data) {
            unsigned char* hole = (unsigned char*)CallMoveToNewRange(data, i, grown);
            CallMoveToNewRange(i, end, hole + m_size * n);
            if (!Properties().m_external)
                CMemMng::FrameFree(data);
        }
        i = grown + (i - data);
        *m_data = grown;
    }
    Properties().m_external = 0;
    return i;
}

// 1800047D0  code/core/containers/vector.cpp:589
unsigned char* ndVectorHelper::LessItemsCopy(unsigned char* i, uint64 n) {
    unsigned char* data = *m_data;
    if (!data || !n)
        return i;
    uint64 count = Properties().m_size;
    unsigned char* last = i + m_size * n;
    unsigned char* end = data + m_size * count;
    CallDestructRange(i, last);
    count -= n;
    if (count == 0) {
        Properties().m_size = 0;
        return data;
    }
    if (last != end)
        CallMoveToNewRange(last, end, i);
    Properties().m_size = (unsigned int)count;
    return i;
}

// 1800048C0  code/core/containers/vector.cpp:626
unsigned char* ndVectorHelper::LessItemsSwap(unsigned char* i, uint64 n) {
    unsigned char* data = *m_data;
    if (!data || !n)
        return i;
    uint64 count = Properties().m_size;
    unsigned char* last = i + m_size * n;
    unsigned char* end = data + m_size * count;
    CallDestructRange(i, last);
    count -= n;
    if (count == 0) {
        Properties().m_size = 0;
        return data;
    }
    unsigned char* tail = end - m_size * n;
    CallMoveToNewRange(tail < last ? last : tail, end, i);
    Properties().m_size = (unsigned int)count;
    return i;
}

// 1800068C0  code/core/containers/vector.cpp:662
void ndVectorHelper::Free() {
    unsigned char* data = *m_data;
    if (!data)
        return;
    CallDestructRange(data, data + m_size * Properties().m_size);
    if (!Properties().m_external)
        CMemMng::FrameFree(data);
    *m_data = nullptr;
    Properties().m_size = 0;
    Properties().m_mantissa = 0;
    Properties().m_exponent = 0;
    Properties().m_external = 0;
}

// 180006970  code/core/containers/vector.cpp:682
void ndVectorHelper::ResizeBuffer(uint64 count, uint64 total, uint64 align) {
    if (total == 0) {
        Properties().m_size = 0;
        return;
    }
    Properties().m_size = (unsigned int)count;
    uint32 capacity = Properties().SetCapacity((uint32)total);
    unsigned char* resized = (unsigned char*)Allocate(m_container, (uint32)m_size * capacity, align);
    unsigned char* data = *m_data;
    if (resized != data) {
        if (data) {
            CallMoveToNewRange(data, data + m_size * count, resized);
            if (!Properties().m_external)
                CMemMng::FrameFree(data);
        }
        *m_data = resized;
    }
    Properties().m_external = 0;
}
