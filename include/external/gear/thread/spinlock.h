// Gear::SpinLock: a recursive lock that spins, giving up its time slice only when others wait too.
#pragma once
#include "fc4.h"

namespace Gear {
class SpinLock {
public:
    SpinLock();
    ~SpinLock();
    void Lock();
    void Unlock();  // does nothing for a thread that doesn't hold it
    bool TryLock();

    struct SpinLockImpl {  // our member names
        volatile long locked;
        int count;
        uint32 owner;
        volatile long waiters;
    };
    SpinLockImpl* _impl;  // points at m_Shadow
    unsigned char m_Shadow[24];
};
FC4_SIZE(SpinLock, 0x20);

template <class T> class AutoLock {
public:
    __forceinline explicit AutoLock(T& lock) : m_lock(&lock) { m_lock->Lock(); }
    __forceinline ~AutoLock() { m_lock->Unlock(); }

private:
    T* m_lock;
};
}  // namespace Gear
