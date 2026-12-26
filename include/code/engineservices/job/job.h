// CJob: a loner task with its parameters, the engine's unit of parallel work.
#pragma once
#include "code/core/mem/dunianew.h"
#include "external/gear/shears/ltsync.h"

class CJobStreams {
public:
    CJobStreams();
    void Reset();

    uint32 unk_0;            // five counts and the stack size in KB, as bit fields
    uint64 m_stream[26];     // the count is the Xbox 360 build's
};

class StreamSplitter {
public:
    __forceinline explicit StreamSplitter(CJobStreams& streams) : m_jobStreams(streams) {}

    CJobStreams& m_jobStreams;
};

class CJob : private Gear::Shears::LonerTask {
public:
    DUNIA_NEW
    CJob();
    virtual ~CJob();  // waits for the job
    void Init(Gear::Shears::TaskExecutorLocal<int>* code, const char* name);
    void UpdateCode(Gear::Shears::TaskExecutorLocal<int>* newCode);
    CJobStreams& BeginRegisterStreams();
    void ExecPrivate(void (*function)(StreamSplitter&));

private:
    friend class CJobListSync;
    CJobStreams m_jobStreams;
};
