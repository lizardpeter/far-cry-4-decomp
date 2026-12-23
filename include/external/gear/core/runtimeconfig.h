// Gear::RunTimeConfig: Gear's settings, changed in place before Gear starts. Only the memory and job system members are
// known on PC; the Xbox 360 build names every one.
#pragma once
#include "fc4.h"

namespace Gear {
struct ExternalAllocator {
    void* (*m_extmalloc)(uint64 size, uint64 alignment);
    void* (*m_extrealloc)(void* p, uint64 size, uint64 alignment);
    void (*m_extfree)(void* p);
};

struct run_time_config {
    unsigned char unk_0[0x178];
    const void* MEMSINGLEALLOCATOR_INSTANCE;  // an ExternalAllocator
    unsigned char unk_180[0x20];
    int SHEARS_THREAD_STACK_SIZE;       // 0x20000
    int SHEARS_FIBER_STACK_SIZE;        // 0x10000
    float SHEARS_WATCHDOG_TIME;
    int SHEARS_RESERVED_THREADS_COUNT;  // logical processors without a worker: 0
    int SHEARS_MINIMUM_THREADS_COUNT;   // 1
    int SHEARS_THREAD_PRIORITY;         // 0
    int SHEARS_FASTTHREAD_PRIORITY;     // 0, for workers 0 and 1
    int SHEARS_WORKERTHREAD_AUTO_AFFINITY;  // 1: a worker is tied to its processor; 2: it isn't
    int unk_1C0;
    int WORKERTHREAD_SPINLOOP_COUNT;              // 100
    int WORKERTHREAD_SPINLOOP_COUNT_FAST_THREAD;  // 500
    int DEFAULT_THREAD_STACK_SIZE;                // 0x10000
    int THREAD_NAME_ENABLE;                       // 2: threads are named for a debugger
};
FC4_OFFSET(run_time_config, SHEARS_THREAD_STACK_SIZE, 0x1A0);
FC4_OFFSET(run_time_config, THREAD_NAME_ENABLE, 0x1D0);

class RunTimeConfig {
public:
    __forceinline static const run_time_config& Get() { return g_CurrentConfig; }
    __forceinline static run_time_config& Set() {
        if (g_CbLockFunction)
            g_CbLockFunction();
        return g_CurrentConfig;
    }

private:
    FC4_EXTERN_MEMBER run_time_config g_CurrentConfig;
    FC4_EXTERN_MEMBER void (*g_CbLockFunction)();
};
}  // namespace Gear
