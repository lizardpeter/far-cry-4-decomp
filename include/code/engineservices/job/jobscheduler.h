// CJobListSync: a group of jobs to wait for.
#pragma once
#include "code/engineservices/job/job.h"

class CJobListSync : public Gear::Shears::LTSync {
public:
    explicit CJobListSync(uint32 backlogSize);
    void ScheduleJob(CJob* job);
    void ScheduleJobs(CJob** first, CJob** last, bool batch);
    static WaitOnFiberMode GetPreferedFiberWaitMode();
};

namespace Gear {
template <class T, int Bits, long long InvalidTicket> class LockFreeFixedSizeQueue {
public:
    __forceinline LockFreeFixedSizeQueue() : m_read(0), m_write(0) {
        for (Value& value : m_buffer) {
            value.m_ticket = InvalidTicket;
            value.m_value = nullptr;
        }
    }

private:
    struct alignas(16) Value {  // our member names
        long long m_ticket;
        T m_value;
    };
    uint32 m_read;
    uint32 m_write;
    Value m_buffer[1 << Bits];
};
}  // namespace Gear

// Keeps the finished jobs, for CJobListSync::Collect.
class CJobListSyncWithCollector : public CJobListSync {
public:
    explicit CJobListSyncWithCollector(uint32 backlogSize);

private:
    Gear::LockFreeFixedSizeQueue<Gear::Shears::LonerTask*, 11, -1> m_jobCollector;
};
FC4_SIZE(CJobListSyncWithCollector, 0x8040);
