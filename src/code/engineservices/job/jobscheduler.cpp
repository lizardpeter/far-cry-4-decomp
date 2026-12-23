#include "code/engineservices/job/jobscheduler.h"

class CEngineServices {
protected:
    FC4_EXTERN_MEMBER CEngineServices* ms_instance;
    friend class CJobListSync;

    unsigned char unk_0[0xD0];
    Gear::Shears::LTSync::WaitOnFiberMode m_fiberWaitMode;  // our name
};

// 1800BAAF0  code/engineservices/job/jobscheduler.cpp:12
CJobListSync::CJobListSync(uint32 backlogSize) : Gear::Shears::LTSync(backlogSize) {}

// 1800BAB10  code/engineservices/job/jobscheduler.cpp:18
void CJobListSync::ScheduleJob(CJob* job) { Schedule(job); }

// 1800BAB20  code/engineservices/job/jobscheduler.cpp:38
void CJobListSync::ScheduleJobs(CJob** first, CJob** last, bool batch) {
    if (batch)
        EnableBatchMode(true);
    for (; first != last; ++first)
        Schedule(*first);
    if (batch)
        EnableBatchMode(false);
}

// 1800BB7F0  code/engineservices/job/jobscheduler.cpp:58
Gear::Shears::LTSync::WaitOnFiberMode CJobListSync::GetPreferedFiberWaitMode() {
    return CEngineServices::ms_instance->m_fiberWaitMode;
}

// 1800BB800  code/engineservices/job/jobscheduler.cpp:66
CJobListSyncWithCollector::CJobListSyncWithCollector(uint32 backlogSize) : CJobListSync(backlogSize) {
    m_collector = &m_jobCollector;
}
