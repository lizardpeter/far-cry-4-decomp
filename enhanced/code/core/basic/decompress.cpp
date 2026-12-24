// P0067. LZO entries are unpacked by as many threads as ask (B0067). The original had one lock and one 64 MB block for all,
// and didn't check that the packed data fits it.
#include "code/core/basic/decompress.h"
#include "threads/exchangepool.h"

extern "C" int lzo1x_decompress(const unsigned char* src, uint64 srcLen, unsigned char* dst, uint64* dstLen, void* workMem);

namespace {
struct Scratch {
    uint64 capacity;
    unsigned char data[8];
};
constexpr uint64 kStep = 0x40000;       // blocks are multiples of this
constexpr uint64 kLargestKept = 0x1000000;
ExchangePool<Scratch, 8> s_scratch;  // a block belongs to one thread from Take to Give; as many threads as like may have one
}  // namespace

static void Release(Scratch* scratch) { VirtualFree(scratch, 0, 0x8000); }

bool LZO_DecompressInPlace(void* dest, uint32 destSize, void* source, uint32 sourceSize) {
    Scratch* scratch = s_scratch.Take();
    if (scratch && scratch->capacity < sourceSize) {
        Release(scratch);
        scratch = nullptr;
    }
    if (!scratch) {
        uint64 size = (sourceSize + 16ull + kStep - 1) & ~(kStep - 1);
        scratch = (Scratch*)VirtualAlloc(nullptr, size, kMemCommit | kMemReserve, kPageReadWrite);
        if (!scratch)
            return false;
        scratch->capacity = size - 16;
    }
    memcpy(scratch->data, source, sourceSize);
    uint64 written = destSize;
    int result = lzo1x_decompress(scratch->data, sourceSize, (unsigned char*)dest, &written, nullptr);
    if (scratch->capacity > kLargestKept || !s_scratch.Give(scratch))
        Release(scratch);
    return result == 0 && written == destSize;
}
