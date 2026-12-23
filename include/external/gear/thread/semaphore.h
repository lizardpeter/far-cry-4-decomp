// Gear::Semaphore: a Win32 semaphore.
#pragma once
#include "fc4.h"

namespace Gear {
class Semaphore {
public:
    Semaphore(uint32 count, uint32 maximum);
    ~Semaphore();
    void Lock();
    void Unlock();

    void* _impl;
};
FC4_SIZE(Semaphore, 8);
}  // namespace Gear
