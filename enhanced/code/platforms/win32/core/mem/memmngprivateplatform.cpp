// P0065. Blocks over 256 bytes come from a Windows heap, which serves threads from separate lists (its low-fragmentation
// heap, up to 16 KB) where Doug Lea's malloc had one lock for everything, NSize included (B0088). And running out of memory
// is no longer silent (B0090): the registered callbacks are called, it is tried again, and the log says so.
//
// Nothing but these functions reached dlmalloc, and they are replaced before the game's first allocation, so no block of
// the one heap is ever given to the other.
#include "runtime/enhanced.h"
#include "code/platforms/win32/core/mem/memmngprivateplatform.h"
#include "fc4_win32.h"

FC4_WINAPI void* HeapCreate(uint32 options, uint64 initialSize, uint64 maximumSize);
FC4_WINAPI void* HeapAlloc(void* heap, uint32 flags, uint64 size);
FC4_WINAPI int HeapFree(void* heap, uint32 flags, void* p);
FC4_ORIGINAL(void, OriginalInit, "?Init@MemMngLowLevelAlloc@@YAXXZ");
using OutOfMemoryCallback = void (*)(unsigned int, const char*);
FC4_EXTERN_STATIC(OutOfMemoryCallback, aOutOfMemCB, [4]);

namespace MemMngLowLevelAlloc {
namespace {
// In front of every block. Written before the block is handed out and read only by whoever has the block, so it needs no
// lock. The mark catches a block freed twice, or a pointer that never came from here.
struct Header {
    void* base;
    uint32 size;
    uint32 mark;
};
static_assert(sizeof(Header) == 16, "blocks are aligned to 16");
constexpr uint32 kInUse = 0x34434658, kFreed = 0x44454546;
void* s_heap;
volatile long s_reports;

Header* GetHeader(void* p) {
    Header* header = (Header*)p - 1;
    if (header->mark == kInUse)
        return header;
    if (_InterlockedIncrement(&s_reports) <= 16)
        EnhancedLog(header->mark == kFreed ? "memory freed twice:" : "not a block of the heap:", (uint64)p);
    return nullptr;
}

void OutOfMemory(uint32 size) {
    if (_InterlockedIncrement(&s_reports) <= 16)
        EnhancedLog("out of memory. Bytes asked for:", size);
    for (auto* callback : aOutOfMemCB)
        if (callback)
            callback(size, "");
}
}  // namespace

void Init() {
    OriginalInit();
    s_heap = HeapCreate(0, 0, 0);
}

void* MallocAligned(uint32 iSize, uint32 uAlign) {
    const uint64 alignment = uAlign > 16 ? uAlign : 16;
    const uint64 total = iSize + alignment;  // HeapAlloc aligns to 16
    void* base = HeapAlloc(s_heap, 0, total);
    if (!base) {
        OutOfMemory(iSize);  // a callback may have freed something
        base = HeapAlloc(s_heap, 0, total);
        if (!base)
            return nullptr;
    }
    Header* p = (Header*)(((uint64)base + sizeof(Header) + alignment - 1) & ~(alignment - 1));
    p[-1] = {base, iSize, kInUse};
    return p;
}

void Free(void* pData) {
    if (!pData)
        return;
    if (Header* header = GetHeader(pData)) {
        header->mark = kFreed;
        HeapFree(s_heap, 0, header->base);
    }
}

unsigned int MSize(void* pData) {
    Header* header = pData ? GetHeader(pData) : nullptr;
    return header ? header->size : 0;
}
}  // namespace MemMngLowLevelAlloc
