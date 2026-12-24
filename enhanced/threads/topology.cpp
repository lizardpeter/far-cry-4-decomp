#include "threads/topology.h"
#include "fc4_win32.h"

struct GroupAffinity {  // GROUP_AFFINITY
    uint64 mask;
    unsigned short group;
    unsigned short reserved[3];
};
struct ProcessorNumber {  // PROCESSOR_NUMBER
    unsigned short group;
    unsigned char number;
    unsigned char reserved;
};
struct CpuSet {  // SYSTEM_CPU_SET_INFORMATION
    uint32 size, type, id;
    unsigned short group;
    unsigned char processor, core, cache, node, efficiency, flags;
    uint32 schedulingClass;
    uint64 allocationTag;
};
FC4_WINAPI int GetLogicalProcessorInformationEx(uint32 relation, void* buffer, uint32* size);
FC4_WINAPI int GetThreadGroupAffinity(void* thread, GroupAffinity* affinity);
FC4_WINAPI int SetThreadIdealProcessorEx(void* thread, const ProcessorNumber* ideal, ProcessorNumber* previous);
FC4_WINAPI void* GetCurrentThread();
FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);

WorkerPlan g_workerPlan;

static uint32 CountBits(uint64 mask) {
    uint32 count = 0;
    for (; mask; mask &= mask - 1)
        count++;
    return count;
}
static uint32 LowestBit(uint64 mask) { return (uint32)__builtin_ctzll(mask); }

bool ParseTopology(Topology& out, const unsigned char* info, uint32 size, unsigned short group, uint64 allowed) {
    enum { RelationCore = 0, RelationCache = 2, RelationPackage = 3 };
    out.count = 0;
    out.group = group;
    out.logicalCount = out.coreCount = out.packageCount = 0;
    uint32 at = 0;
    const auto next = [&](uint32& relation) -> const unsigned char* {
        if (at + 8 > size)
            return nullptr;
        const unsigned char* record = info + at;
        uint32 length = *(const uint32*)(record + 4);
        if (length < 8 || length > size - at)
            return nullptr;
        relation = *(const uint32*)record;
        at += length;
        return record + 8;
    };

    uint32 relation;
    while (const unsigned char* body = next(relation)) {
        if (relation == RelationPackage)
            out.packageCount++;
        if (relation != RelationCore)
            continue;
        out.coreCount++;
        const uint32 groups = *(const unsigned short*)(body + 22);
        const GroupAffinity* masks = (const GroupAffinity*)(body + 24);
        for (uint32 i = 0; i < groups; i++) {
            out.logicalCount += CountBits(masks[i].mask);
            if (masks[i].group == group && (masks[i].mask & allowed) && out.count < 64) {
                Topology::Core& core = out.cores[out.count++];
                core.mask = masks[i].mask & allowed;
                core.efficiency = body[1];
                core.cache = 0;
            }
        }
    }
    unsigned char cache = 0;
    at = 0;
    while (const unsigned char* body = next(relation)) {
        if (relation != RelationCache || body[0] != 3)
            continue;
        cache++;
        // A count of 0 is what Windows 10 writes, for one mask.
        const uint32 groups = *(const unsigned short*)(body + 30) ? *(const unsigned short*)(body + 30) : 1;
        const GroupAffinity* masks = (const GroupAffinity*)(body + 32);
        for (uint32 i = 0; i < groups; i++)
            for (uint32 k = 0; k < out.count; k++)
                if (masks[i].group == group && (masks[i].mask & out.cores[k].mask))
                    out.cores[k].cache = cache;
    }
    return out.count != 0;
}

void PlanWorkers(WorkerPlan& out, const Topology& topology) {
    unsigned char fastest = 0, slowest = 255;
    uint32 logical = 0;
    for (uint32 i = 0; i < topology.count; i++) {
        const Topology::Core& core = topology.cores[i];
        fastest = core.efficiency > fastest ? core.efficiency : fastest;
        slowest = core.efficiency < slowest ? core.efficiency : slowest;
        logical += CountBits(core.mask);
    }
    uint32 fast = 0;
    unsigned char sharing[256] = {};  // fast cores on each L3 cache
    out.fastProcessors = 0;
    for (uint32 i = 0; i < topology.count; i++) {
        if (topology.cores[i].efficiency == fastest) {
            fast++;
            sharing[topology.cores[i].cache]++;
            if (fastest != slowest)
                out.fastProcessors |= topology.cores[i].mask;
        }
    }

    // One worker for each fast core. Below 8 the other processors, slower cores or second threads, are worth having too.
    // At least 4: the game loop, the renderer (which never leaves its worker) and AI have one each, and jobs need one.
    uint32 count = fast;
    if (count < 8)
        count = logical < 8 ? logical : 8;
    if (count < 4)
        count = 4;
    if (count > WorkerPlan::kMaxWorkers)
        count = WorkerPlan::kMaxWorkers;
    out.count = count;
    out.group = topology.group;

    // The fast cores first, those on the largest shared cache before others, and the one with processor 0, where Windows
    // handles most interrupts, after the rest of its cache. Workers 0 and 1 are the game loop and the renderer.
    unsigned char order[64];
    for (uint32 i = 0; i < topology.count; i++) {
        const auto rank = [&](uint32 k) {
            const Topology::Core& core = topology.cores[k];
            bool first = topology.group == 0 && (core.mask & 1);
            return (uint32)(fastest - core.efficiency) << 17 | (uint32)(255 - sharing[core.cache]) << 9 |
                   (uint32)core.cache << 1 | (first ? 1u : 0u);
        };
        uint32 at = i;
        for (; at > 0 && rank(order[at - 1]) > rank(i); at--)
            order[at] = order[at - 1];
        order[at] = (unsigned char)i;
    }
    // More workers than cores start again with each core's next processor. Processor 0 is its core's last choice.
    for (uint32 i = 0; i < count; i++) {
        uint64 mask = topology.cores[order[i % topology.count]].mask;
        const uint32 first = topology.group == 0 && (mask & 1) ? 1 : 0;
        for (uint32 skip = (i / topology.count + first) % CountBits(mask); skip; skip--)
            mask &= mask - 1;
        out.ideal[i] = (unsigned char)LowestBit(mask);
    }
}

void ReadTopology(Topology& out) {
    GroupAffinity here = {};
    GetThreadGroupAffinity(GetCurrentThread(), &here);
    uint64 processMask = 0, systemMask = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask);
    // Both are 0 when the process has threads in several groups.
    uint64 allowed = processMask ? processMask : here.mask;

    uint32 size = 0;
    GetLogicalProcessorInformationEx(0xFFFF, nullptr, &size);
    unsigned char* info = size ? (unsigned char*)VirtualAlloc(nullptr, size, kMemCommit | kMemReserve, kPageReadWrite) : nullptr;
    bool known = info && GetLogicalProcessorInformationEx(0xFFFF, info, &size) &&
                 ParseTopology(out, info, size, here.group, allowed);
    if (info)
        VirtualFree(info, 0, 0x8000);  // MEM_RELEASE
    if (known)
        return;
    // Each processor for a core of its own.
    out.count = 0;
    out.group = here.group;
    if (!allowed)
        allowed = 1;
    for (uint64 mask = allowed; mask; mask &= mask - 1)
        out.cores[out.count++] = {mask & (0 - mask), 0, 0};
    out.logicalCount = out.coreCount = out.count;
    out.packageCount = 1;
}

// The processors in `mask` as the thread's CPU sets: Windows keeps to them but may still overrule it, unlike an affinity.
static void PreferProcessors(unsigned short group, uint64 mask) {
    using GetSets = int(void* sets, uint32 size, uint32* needed, void* process, uint32 flags);
    using SetSets = int(void* thread, const uint32* ids, uint32 count);
    void* kernel = GetModuleHandleW(L"kernel32.dll");  // Windows 10 and later have these
    GetSets* getSets = (GetSets*)GetProcAddress(kernel, "GetSystemCpuSetInformation");
    SetSets* setSets = (SetSets*)GetProcAddress(kernel, "SetThreadSelectedCpuSets");
    if (!getSets || !setSets)
        return;
    alignas(8) unsigned char buffer[256 * sizeof(CpuSet)];
    uint32 size = 0, ids[64], count = 0;
    if (!getSets(buffer, sizeof(buffer), &size, GetCurrentProcess(), 0))
        return;
    for (uint32 at = 0; at + sizeof(CpuSet) <= size;) {
        const CpuSet& set = *(const CpuSet*)(buffer + at);
        if (set.size < sizeof(CpuSet))
            return;
        if (set.type == 0 && set.group == group && set.processor < 64 && mask >> set.processor & 1 && count < 64)
            ids[count++] = set.id;
        at += set.size;
    }
    if (count)
        setSets(GetCurrentThread(), ids, count);
}

void PlaceWorker(uint32 worker) {
    const WorkerPlan& plan = g_workerPlan;
    if (worker >= plan.count)
        return;
    ProcessorNumber ideal = {plan.group, plan.ideal[worker], 0};
    SetThreadIdealProcessorEx(GetCurrentThread(), &ideal, nullptr);
    if (worker < 2 && plan.fastProcessors)
        PreferProcessors(plan.group, plan.fastProcessors);
}
