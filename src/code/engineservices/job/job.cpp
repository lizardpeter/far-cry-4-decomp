#include "code/engineservices/job/job.h"
#include "code/core/mem/memmng.h"
#include "external/gear/system/system.h"
#include "fc4_win32.h"

long g_JobCount;

// 1800BB740  code/engineservices/job/job.cpp:29
CJob::CJob() {
    m_baseTask = nullptr;
    _InterlockedIncrement(&g_JobCount);
}

// 1800BB780  code/engineservices/job/job.cpp:38
void CJob::Init(Gear::Shears::TaskExecutorLocal<int>* code, const char* /*name*/) {
    m_baseTask = (Gear::Shears::BaseTask*)code;
    m_data = this;
}

// 1800BB790  code/engineservices/job/job.cpp:45
CJob::~CJob() {
    while (IsExecuting())
        Gear::System::YieldCPU();
    _InterlockedDecrement(&g_JobCount);
}

// 1800BAAB0  code/engineservices/job/job.cpp:107
CJobStreams& CJob::BeginRegisterStreams() {
    m_jobStreams.Reset();
    return m_jobStreams;
}

// 1800BB7E0  code/engineservices/job/job.cpp:169
void CJob::UpdateCode(Gear::Shears::TaskExecutorLocal<int>* newCode) {
    if (m_baseTask != (Gear::Shears::BaseTask*)newCode)
        m_baseTask = (Gear::Shears::BaseTask*)newCode;
}

// 1800BAAD0  code/engineservices/job/job.cpp:185
void CJob::ExecPrivate(void (*function)(StreamSplitter&)) {
    StreamSplitter splitter(m_jobStreams);
    function(splitter);
}
