// A few spare things that any thread may borrow. Whoever takes a pointer out of a slot does it with an atomic exchange, so
// it has it alone until it puts it back; nothing is read through a pointer that isn't owned, so nothing can be reused
// under a reader (no ABA). There is no order among waiters because nobody waits: an empty pool answers null.
#pragma once
#include "fc4_win32.h"

extern "C" void* _InterlockedCompareExchangePointer(void* volatile*, void* exchange, void* comparand);
#pragma intrinsic(_InterlockedCompareExchangePointer)

template <class T, int Count> class ExchangePool {
public:
    T* Take() {
        for (void* volatile& slot : m_slots)
            if (slot)
                if (void* p = _InterlockedExchangePointer(&slot, nullptr))
                    return (T*)p;
        return nullptr;
    }
    bool Give(T* p) {  // false when it is full: the caller frees it
        for (void* volatile& slot : m_slots)
            if (!slot && !_InterlockedCompareExchangePointer(&slot, p, nullptr))
                return true;
        return false;
    }

private:
    void* volatile m_slots[Count];
};
