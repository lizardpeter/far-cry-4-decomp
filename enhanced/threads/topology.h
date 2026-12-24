// The computer's cores, and which of them the job system's workers should prefer.
#pragma once
#include "fc4.h"

// The cores a thread of this process can run on without changing its processor group, 64 processors at most.
struct Topology {
    struct Core {
        uint64 mask;               // its processors that the process may use
        unsigned char efficiency;  // Windows' class: the highest is the fastest kind of core
        unsigned char cache;       // cores with the same number share an L3 cache
    };
    uint32 count;
    Core cores[64];
    unsigned short group;
    // Of the whole computer, all groups:
    uint32 logicalCount, coreCount, packageCount;
};

struct WorkerPlan {
    enum { kMaxWorkers = 16 };  // TaskPrionity has 2 bits for each of 16 workers
    uint32 count;
    unsigned short group;
    unsigned char ideal[kMaxWorkers];  // where Windows should start looking for a place for each worker
    uint64 fastProcessors;             // of the fastest cores if there are several kinds, else 0
};

// `info`: GetLogicalProcessorInformationEx's answer for RelationAll. `allowed`: the processors of `group` that the
// process may use. False if there are none.
bool ParseTopology(Topology& out, const unsigned char* info, uint32 size, unsigned short group, uint64 allowed);
void PlanWorkers(WorkerPlan& out, const Topology& topology);

void ReadTopology(Topology& out);     // of this computer
void PlaceWorker(uint32 worker);      // the calling thread, by g_workerPlan
extern WorkerPlan g_workerPlan;       // set by HardwareInfo's constructor, before there are workers
