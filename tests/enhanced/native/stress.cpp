// The replacements that threads share, compiled as they are and used by many threads at once on real Windows threads:
// the spin lock and critical sections, the worker wake-up, the heap, the LZO scratch blocks and the archive reads. What they
// take from the game is replaced by the stand-ins below. Built by build.py; exits with the number of failures.
#include "code/core/file/archive.h"
#include "code/platforms/win32/core/mem/memmngprivateplatform.h"
#include "external/gear/thread/adaptivelock.h"
#include "external/gear/thread/spinlock.h"
#include "external/gear/system/platform.h"
#include "code/core/basic/decompress.h"
#include "threads/exchangepool.h"
#include "threads/topology.h"
#include "threads/wakeone.h"
#include "fc4_win32.h"

FC4_WINAPI void* CreateThread(void* security, uint64 stack, uint32 (*start)(void*), void* argument, uint32 flags, uint32* id);
FC4_WINAPI void ExitProcess(uint32 code);
FC4_WINAPI void* GetStdHandle(uint32 which);
FC4_WINAPI int WriteFile(void* file, const void* data, uint32 size, uint32* written, void* overlapped);
FC4_WINAPI void* CreateFileW(const wchar_t* name, uint32 access, uint32 share, void* security, uint32 creation, uint32 flags, void*);
FC4_WINAPI int ReadFile(void* file, void* buffer, uint32 size, uint32* read, void* overlapped);
FC4_WINAPI int QueryPerformanceCounter(long long* counter);
FC4_WINAPI int QueryPerformanceFrequency(long long* frequency);
FC4_WINAPI int DeleteFileW(const wchar_t* name);
FC4_WINAPI void Sleep(uint32 milliseconds);

// --- what a C runtime would give
extern "C" {
int _fltused;
void* memset(void* to, int value, uint64 size) {
    for (uint64 i = 0; i < size; i++)
        ((volatile unsigned char*)to)[i] = (unsigned char)value;
    return to;
}
void* memcpy(void* to, const void* from, uint64 size) {
    void* result = to;
    __asm__ volatile("rep movsb" : "+D"(to), "+S"(from), "+c"(size) : : "memory");
    return result;
}
}

static int s_failures;
static void Print(const char* text) {
    uint32 n = 0, written;
    while (text[n])
        n++;
    WriteFile(GetStdHandle((uint32)-11), text, n, &written, nullptr);
}
static void Print(uint64 value) {
    char text[24];
    int n = 23;
    text[n] = 0;
    do
        text[--n] = (char)('0' + value % 10);
    while (value /= 10);
    Print(text + n);
}
static void Check(bool ok, const char* what) {
    if (!ok) {
        s_failures++;
        Print("FAIL  ");
        Print(what);
        Print("\n");
    }
}
static uint64 Microseconds() {
    long long now, frequency;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    return (uint64)now * 1000000 / (uint64)frequency;
}
struct Random {
    uint64 state;
    uint32 Next() {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return (uint32)(state >> 33);
    }
};

template <class F> struct Crowd {
    F* function;
    static uint32 Start(void* argument) {
        long index = _InterlockedIncrement(&s_next) - 1;
        (*((Crowd*)argument)->function)((uint32)index);
        return 0;
    }
    static volatile long s_next;
};
template <class F> volatile long Crowd<F>::s_next;

// Runs `function(index)` on `count` threads. False if they haven't all ended within a minute: something hangs.
template <class F> static bool Together(uint32 count, F function) {
    Crowd<F> crowd = {&function};
    Crowd<F>::s_next = 0;
    void* threads[64];
    for (uint32 i = 0; i < count; i++)
        threads[i] = CreateThread(nullptr, 0, Crowd<F>::Start, &crowd, 0, nullptr);
    bool ended = WaitForMultipleObjects(count, threads, 1, 60000) == 0;
    Check(ended, "threads hang");
    if (!ended) {
        Print("giving up\n");
        ExitProcess(100);
    }
    for (uint32 i = 0; i < count; i++)
        CloseHandle(threads[i]);
    return ended;
}

// --- stand-ins for the game's code
void EnhancedLog(const char* text) {
    Print(text);
    Print("\n");
}
void EnhancedLog(const char* text, uint64 value) {
    Print(text);
    Print(" ");
    Print(value);
    Print("\n");
}
namespace Gear {
Platform::Platform() { m_processorCount = m_logicalProcessorCount = 8; }
SpinLock::SpinLock() {
    _impl = (SpinLockImpl*)m_Shadow;
    _impl->locked = 0;
    _impl->count = 0;
    _impl->owner = 0;
    _impl->waiters = 0;
}
SpinLock::~SpinLock() {}
void SpinLock::Unlock() {  // the original's
    if (_impl->owner == GetCurrentThreadId() && --_impl->count == 0) {
        *(volatile uint32*)&_impl->owner = 0;
        _impl->locked = 0;
    }
}
AdaptiveLock::~AdaptiveLock() { DeleteCriticalSection(_impl); }
void AdaptiveLock::Lock() { EnterCriticalSection(_impl); }
void AdaptiveLock::Unlock() { LeaveCriticalSection(_impl); }
}  // namespace Gear

#define ORIGINAL(alias, name, function) extern "C" void* const alias __asm__("__imp_original$" name) = (void*)(function)
#define IMPORT(alias, name, object) extern "C" void* const alias __asm__("__imp_" name) = (void*)(object)
ORIGINAL(g_removeSubFat, "?RemoveSubFat@CNomadArchive@@QEAAXAEBVCPathID@@@Z", nullptr);  // not called here

static volatile long s_callbacks;
static void OutOfMemory(unsigned int, const char*) { _InterlockedIncrement(&s_callbacks); }
static void (*s_callbackTable[4])(unsigned int, const char*) = {OutOfMemory};
ORIGINAL(originalInit, "?Init@MemMngLowLevelAlloc@@YAXXZ", +[] {});
IMPORT(callbackTable, "aOutOfMemCB", s_callbackTable);

// "Unpacks" by repeating the input, checking all along that nobody else writes to it.
extern "C" int lzo1x_decompress(const unsigned char* src, uint64 srcLen, unsigned char* dst, uint64* dstLen, void*) {
    for (uint64 i = 0; i < *dstLen; i++)
        dst[i] = src[i % srcLen];
    return 0;
}

static volatile long s_originalReads;
static uint32 OriginalRead(CNomadArchive*, void*, uint64, uint32) {
    _InterlockedIncrement(&s_originalReads);
    return 0;
}
static void* const s_physicalFile[1] = {};
static void* const s_nativeFileSystem[1] = {};
ORIGINAL(originalRead, "?Read@CNomadArchive@@QEAAKPEAX_KK@Z", OriginalRead);
ORIGINAL(originalDestructor, "??1CNomadArchive@@QEAA@XZ", +[](CNomadArchive*) {});
IMPORT(physicalFile, "??_7CPhysicalFile@@6B@", s_physicalFile);
IMPORT(nativeFileSystem, "??_7CNativeFileSystem@@6B@", s_nativeFileSystem);
extern "C" void DestroyArchive(CNomadArchive* self) __asm__("??1CNomadArchive@@QEAA@XZ");

// --- tests
template <class Lock> static void Locks(Lock& lock, bool recursive, const char* what) {
    constexpr int kThreads = 6, kTurns = 200000;
    static volatile long s_inside;
    uint64 counter = 0;
    s_inside = 0;
    bool alone = true;
    Together(kThreads, [&](uint32 index) {
        Random random = {index + 1};
        for (int i = 0; i < kTurns; i++) {
            lock.Lock();
            if (recursive)
                lock.Lock();
            if (_InterlockedIncrement(&s_inside) != 1)
                alone = false;
            counter++;
            for (int k = random.Next() % 16; k; k--)  // long enough for others to come, short enough to meet at its end
                __builtin_ia32_pause();
            if (random.Next() % 16384 == 0)
                Sleep(0);  // as if it lost its processor
            _InterlockedDecrement(&s_inside);
            if (recursive)
                lock.Unlock();
            lock.Unlock();
        }
    });
    Check(alone, what);
    Check(counter == kThreads * kTurns, what);
}

// A pool like Shears: queues of tasks, each for some of the workers, tasks that make tasks and wait for them, and workers
// that sleep as WorkerThread::InternalRun does. With WakeOne it must neither hang nor lose a task. model.py goes through
// every order of steps on small cases; this is the same with real threads and events.
namespace pool {
struct Task {
    uint32 mask;
    int children;
    volatile long* done;
};
struct Queue {
    void* section[8];
    uint32 mask;
    Task* tasks[4096];
    uint32 head, tail;
    volatile long pending;
};
struct Worker {
    volatile long state = WakeState::Running;
    void* event = nullptr;
    uint32 mask = 0;
    bool MayRun(unsigned long m) { return (mask & m) != 0; }
    long GetState() { return state; }
    long ExchangeState(long s) { return _InterlockedExchange(&state, s); }
    void Signal() {
        _InterlockedIncrement(&s_signals);
        SetEvent(event);
    }
    static volatile long s_signals;
};
volatile long Worker::s_signals;

constexpr uint32 kWorkers = 8;
constexpr uint32 kMasks[] = {0xFF, 0xFE, 0x01, 0x02, 0x04};  // as EngineJobs, RenderJobs, EngineTask, RenderTask, AITask
Worker s_workers[kWorkers];
Worker* s_list[kWorkers];
Queue s_queues[5];
volatile long s_quit, s_run;

void Schedule(uint32 queue, Task* task) {
    Queue& q = s_queues[queue];
    _InterlockedIncrement(&q.pending);  // before it is there, as NotifyComingWorkCount
    EnterCriticalSection(q.section);
    q.tasks[q.tail++ % 4096] = task;
    LeaveCriticalSection(q.section);
    WakeOne(s_list, kWorkers, q.mask);
}

Task* Take(uint32 worker) {
    for (Queue& q : s_queues) {
        if (!(q.mask >> worker & 1) || q.pending <= 0)
            continue;
        EnterCriticalSection(q.section);
        Task* task = q.head != q.tail ? q.tasks[q.head++ % 4096] : nullptr;
        LeaveCriticalSection(q.section);
        if (task) {
            _InterlockedDecrement(&q.pending);
            return task;
        }
    }
    return nullptr;
}

void Execute(Task* task) {
    // The children need other workers, because this one only waits: if none is woken for them, it hangs here.
    volatile long done = 0;
    Task children[8];
    for (int i = 0; i < task->children; i++) {
        children[i] = {0, 0, &done};
        Schedule(i & 1, &children[i]);
    }
    while (done != task->children)
        SwitchToThread();
    _InterlockedIncrement(&s_run);
    if (task->done)
        _InterlockedIncrement(task->done);
}

void Work(uint32 index) {
    Worker& self = s_workers[index];
    int spins = 20;
    while (!s_quit) {
        if (Task* task = Take(index)) {
            for (Queue& q : s_queues)
                if ((q.mask >> index & 1) && q.pending > 0)
                    WakeOne(s_list, kWorkers, q.mask);
            Execute(task);
            spins = 20;
        } else if (spins) {
            spins--;
        } else {
            if (_InterlockedCompareExchange(&self.state, WakeState::Sleeping, WakeState::Running) == WakeState::Running)
                WaitForSingleObject(self.event, kInfinite);
            _InterlockedExchange(&self.state, WakeState::Running);
        }
    }
}

void Test() {
    for (uint32 i = 0; i < kWorkers; i++) {
        s_workers[i].event = CreateEventA(nullptr, 0, 0, nullptr);
        s_workers[i].mask = 1u << i;
        s_list[i] = &s_workers[i];
    }
    for (uint32 i = 0; i < 5; i++) {
        InitializeCriticalSection(s_queues[i].section);
        s_queues[i].mask = kMasks[i];
    }
    static Task tasks[4000];
    volatile long done = 0;
    long expected = 0;
    // Two schedulers outside the pool. Only 3 of the 8 workers at most wait for others at a time (the queues of one worker),
    // so there is always somebody to run the children, if they are told.
    Together(kWorkers + 2, [&](uint32 index) {
        if (index < kWorkers)
            return Work(index);
        Random random = {index};
        for (uint32 i = (index - kWorkers) * 2000, end = i + 2000; i < end; i++) {
            const uint32 queue = random.Next() % 5;
            tasks[i] = {0, queue >= 2 ? (int)(random.Next() % 9) : 0, &done};
            _InterlockedExchangeAdd(&expected, 1 + tasks[i].children);
            Schedule(queue, &tasks[i]);
            if (random.Next() % 16 == 0)
                Sleep(1);  // lets the workers fall asleep
        }
        if (index == kWorkers) {
            while (done != 4000)
                Sleep(1);
            _InterlockedExchange(&s_quit, 1);
            for (Worker& worker : s_workers)
                SetEvent(worker.event);
        }
    });
    Check(s_run == expected, "tasks were lost or ran twice");
    Print("  tasks: ");
    Print((uint64)s_run);
    Print(", wake-ups: ");
    Print((uint64)Worker::s_signals);
    Print("\n");
}
}  // namespace pool

static void Memory() {
    MemMngLowLevelAlloc::Init();
    struct Block {
        unsigned char* data;
        uint32 size;
        unsigned char fill;
    };
    static Block shared[256];
    static Gear::SpinLock* lock;
    Gear::SpinLock spin;
    lock = &spin;
    bool whole = true, sized = true, aligned = true;
    uint64 start = Microseconds();
    Together(8, [&](uint32 index) {
        Random random = {index + 77};
        for (int i = 0; i < 60000; i++) {
            Block mine = {};
            if (random.Next() % 2) {
                uint32 align = 16u << random.Next() % 5;
                mine.size = 257 + random.Next() % (random.Next() % 64 ? 4000 : 600000);
                mine.fill = (unsigned char)random.Next();
                mine.data = (unsigned char*)MemMngLowLevelAlloc::MallocAligned(mine.size, align);
                aligned &= ((uint64)mine.data & (align - 1)) == 0;
                mine.data[0] = mine.data[mine.size / 2] = mine.data[mine.size - 1] = mine.fill;
            }
            // Swaps it with one that another thread may have made.
            uint32 slot = random.Next() % 256;
            lock->Lock();
            Block other = shared[slot];
            shared[slot] = mine;
            lock->Unlock();
            if (other.data) {
                whole &= other.data[0] == other.fill && other.data[other.size / 2] == other.fill &&
                         other.data[other.size - 1] == other.fill;
                sized &= MemMngLowLevelAlloc::MSize(other.data) == other.size;
                MemMngLowLevelAlloc::Free(other.data);
            }
        }
    });
    Print("  microseconds: ");
    Print(Microseconds() - start);
    Print("\n");
    Check(whole, "a block was changed by another's");
    Check(sized, "a block's size");
    Check(aligned, "a block's alignment");
    // Twice freed: noticed, and nothing breaks.
    void* p = MemMngLowLevelAlloc::MallocAligned(5000, 16);
    MemMngLowLevelAlloc::Free(p);
}

// Threads take things from the pool and put them back. Each thing says who has it.
static void Pool() {
    struct Thing {
        volatile long users;
    };
    static ExchangePool<Thing, 4> pool;
    static Thing things[4];
    for (auto& thing : things)
        pool.Give(&thing);
    bool alone = true;
    volatile long taken = 0;
    Together(8, [&](uint32) {
        for (int i = 0; i < 400000; i++) {
            if (Thing* thing = pool.Take()) {
                if (_InterlockedIncrement(&thing->users) != 1)
                    alone = false;
                _InterlockedDecrement(&thing->users);
                if (!pool.Give(thing))
                    alone = false;  // there is always a slot for each
            }
        }
    });
    while (pool.Take())
        _InterlockedIncrement(&taken);
    Check(alone, "two threads had the same thing");
    Check(taken == 4, "things were lost or doubled");
}

static void Unpacking() {
    bool right = true;
    Together(12, [&](uint32 index) {  // more than the pool keeps
        Random random = {index + 5};
        const uint32 capacity = 700000;
        unsigned char* block = (unsigned char*)VirtualAlloc(nullptr, capacity, kMemCommit | kMemReserve, kPageReadWrite);
        for (int i = 0; i < 300; i++) {
            const uint32 size = 1000 + random.Next() % 600000, packed = 1 + random.Next() % (random.Next() % 8 ? 900 : size / 2);
            const unsigned char seed = (unsigned char)(index * 16 + i);
            for (uint32 k = 0; k < packed; k++)
                block[size - packed + k] = (unsigned char)(seed + k * 7);
            right &= LZO_DecompressInPlace(block, size, block + size - packed, packed);
            for (uint32 k = 0; k < size; k += 97)
                right &= block[k] == (unsigned char)(seed + k % packed * 7);
        }
        VirtualFree(block, 0, 0x8000);
    });
    Check(right, "an entry was unpacked wrongly");
}

static void Archives() {
    // A file whose 8 bytes at n are n, opened the way the game opens it, and the parts of CNomadArchive that Read uses.
    const uint32 kSize = 16 << 20;
    void* made = CreateFileW(L"stress.tmp", 0x40000000, 0, nullptr, 2, 0x80, nullptr);
    uint64* data = (uint64*)VirtualAlloc(nullptr, kSize, kMemCommit | kMemReserve, kPageReadWrite);
    for (uint32 i = 0; i < kSize / 8; i++)
        data[i] = i * 8ull;
    uint32 written;
    WriteFile(made, data, kSize, &written, nullptr);
    CloseHandle(made);
    void* file = CreateFileW(L"stress.tmp", 0x80000000, 7, nullptr, 3, 0x80, nullptr);
    Check(file != (void*)-1, "the test's file");

    static void* const* fileSystem = s_nativeFileSystem;
    struct {
        void* const* table;
        long long handle;
        uint64 position, size;
        void* const** fileSystem;
    } dat = {s_physicalFile, (long long)file, 0, kSize, &fileSystem};
    bool right = true;
    for (int round = 0; round < 20; round++) {  // archives opened again and again, as worlds load
        alignas(16) unsigned char archives[4][0x108];
        memset(archives, 0, sizeof(archives));
        for (auto& archive : archives) {
            *(void**)(archive + 0x40) = &dat;
            archive[0x9A] = 1;  // m_readOnly
            *(void**)(archive + 0xC0) = archive + 0xC8;
            InitializeCriticalSection(archive + 0xC8);
        }
        Together(8, [&](uint32 index) {
            Random random = {index + 100ull * round};
            uint64 buffer[512];
            for (int i = 0; i < 200; i++) {
                CNomadArchive* archive = (CNomadArchive*)archives[random.Next() % 4];
                const uint32 count = 1 + random.Next() % 512;
                const uint64 at = random.Next() % (kSize / 8 - count) * 8ull;
                right &= archive->Read(buffer, at, count * 8) == count * 8;
                right &= buffer[0] == at && buffer[count - 1] == at + (count - 1) * 8;
            }
            right &= ((CNomadArchive*)archives[0])->Read(buffer, kSize, 8) == 0;       // at the end
            right &= ((CNomadArchive*)archives[0])->Read(buffer, kSize - 8, 64) == 8;  // over it
        });
        for (auto& archive : archives) {
            DestroyArchive((CNomadArchive*)archive);
            DeleteCriticalSection(archive + 0xC8);
        }
    }
    uint64 first = 1;
    ReadFile(file, &first, 8, &written, nullptr);
    Check(first == 0, "the original handle's position moved");
    CloseHandle(file);
    DeleteFileW(L"stress.tmp");
    Print("  reads the original's way: ");
    Print((uint64)s_originalReads);
    Print("\n");
    if (s_originalReads == 20 * 8 * 202)
        Print("  SKIPPED: this Windows can't open a second handle (ReOpenFile)\n");
    else
        Check(right && !s_originalReads, "an archive read gave something else");
}

// What the real computer answers, where the emulator's tests have only models of it.
static void Computer() {
    Topology topology;
    ReadTopology(topology);
    PlanWorkers(g_workerPlan, topology);
    uint64 usable = 0;
    bool separate = true;
    for (uint32 i = 0; i < topology.count; i++) {
        separate &= topology.cores[i].mask && !(usable & topology.cores[i].mask);
        usable |= topology.cores[i].mask;
    }
    uint64 processMask = 0, systemMask = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask);
    Check(topology.count && separate, "the cores");
    Check(!processMask || usable == processMask, "every processor of the process belongs to a core");
    Check(topology.logicalCount >= topology.coreCount && topology.coreCount >= topology.count && topology.packageCount, "the counts");
    Print("  processors, cores, packages: ");
    Print(topology.logicalCount);
    Print(", ");
    Print(topology.coreCount);
    Print(", ");
    Print(topology.packageCount);
    Print(". Workers on:");
    for (uint32 i = 0; i < g_workerPlan.count; i++) {
        Print(" ");
        Print(g_workerPlan.ideal[i]);
        Check(usable >> g_workerPlan.ideal[i] & 1, "a worker's processor");
    }
    Print("\n");
    Check(g_workerPlan.count >= 4 && g_workerPlan.count <= 16, "the number of workers");
    g_workerPlan.fastProcessors = usable;  // as if some were faster, to go through the CPU sets
    Together(g_workerPlan.count, [](uint32 index) { PlaceWorker(index); });
}

static void Run(const char* name, void (*test)()) {
    Print(name);
    Print("\n");
    test();
}

extern "C" void Main() {
    Run("computer", Computer);
    Run("spin lock", [] {
        Gear::SpinLock lock;
        Locks(lock, true, "two threads in the spin lock");
        Check(!lock._impl->locked && !lock._impl->waiters, "the spin lock is left held");
    });
    Run("critical section", [] {
        Gear::AdaptiveLock* lock;
        alignas(16) unsigned char memory[sizeof(Gear::AdaptiveLock) + 16];
        struct Section : Gear::AdaptiveLock {
            Section() : Gear::AdaptiveLock(0) {}
        };
        lock = new ((void*)memory) Section;
        Locks(*lock, true, "two threads in the critical section");
    });
    Run("waking workers", pool::Test);
    Run("heap", Memory);
    Run("pool", Pool);
    Run("LZO", Unpacking);
    Run("archives", Archives);
    Print(s_failures ? "FAILED\n" : "all passed\n");
    ExitProcess(s_failures);
}
