// Shears, Gear's job system: which workers a task may run on, and in which order.
#pragma once
#include "fc4.h"

namespace Gear {
namespace Shears {
enum GPUSyncMode { GPUSyncMode_Disabled, GPUSyncMode_Enabled };

// The names of the first three are ours; a worker takes the lowest number first.
enum TaskPriority { TaskPriority_High, TaskPriority_Normal, TaskPriority_Low, TaskPriority_None };

// One bit for each worker, in the order of HardwareInfo's logical threads.
class TaskAffinity {
public:
    __forceinline explicit TaskAffinity(uint32 mask = 0) : m_affinityMask(mask) {}
    void SetAffinity(unsigned short id);  // adds the worker of (core | thread in the core << 8)
    void RemoveAffinity(unsigned short id);
    __forceinline uint32 GetMask() const { return m_affinityMask; }

    static TaskAffinity m_affinityAll;
    static TaskAffinity m_affinityFirst;
    static TaskAffinity m_affinityAllButFirst;
    static TaskAffinity m_affinityLastOne;
    static TaskAffinity m_affinityLocal;
    static TaskAffinity m_affinitySatellite;

private:
    friend class Executor;
    static void InitDefaultAffinity();

    uint32 m_affinityMask;
};

// "Priority and affinity": two bits for each worker, so 16 workers at most. Any beyond that get no tasks.
class TaskPrionity {
public:
    enum { kBitPerPrio = 2, kMaxCPUCount = 16 };

    __forceinline TaskPrionity() : m_prionity(~0ul) {}
    __forceinline TaskPrionity(TaskAffinity affinity, TaskPriority priority) : m_prionity(~0ul) {
        SetPrionity(affinity, priority);
    }
    __forceinline TaskPrionity& SetPrionity(TaskAffinity affinity, TaskPriority priority) {
        uint32 shift = 0;
        for (uint32 mask = affinity.GetMask() & 0xFFFF; mask; mask >>= 1, shift += kBitPerPrio) {
            if (mask & 1)
                m_prionity = (m_prionity & ~(3u << shift)) | ((uint32)priority << shift);
        }
        return *this;
    }
    __forceinline void RemoveAffinity(TaskAffinity affinity) { SetPrionity(affinity, TaskPriority_None); }
    __forceinline TaskAffinity GetAffinity() const {
        uint32 mask = 0;
        for (uint32 i = 0; i < kMaxCPUCount; i++) {
            if ((m_prionity >> i * kBitPerPrio & 3) != TaskPriority_None)
                mask |= 1u << i;
        }
        return TaskAffinity(mask);
    }

private:
    uint32 m_prionity;
};
}  // namespace Shears
}  // namespace Gear
