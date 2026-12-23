#include "code/platforms/win32/core/mem/memmngprivateplatform.h"

// code/platforms/win32/core/mem/dlmalloc.h, not reconstructed.
extern "C" void* dlmalloc(uint64 bytes);
extern "C" void dlfree(void* mem);

namespace MemMngLowLevelAlloc {
struct malloc_state;
struct malloc_chunk {
    uint64 prev_foot;
    uint64 head;  // size, with the flags below in the low bits
};
enum : uint64 { PINUSE_BIT = 1, CINUSE_BIT = 2, FLAG4_BIT = 4 };

FC4_EXTERN_STATIC(malloc_state, _gm_);
void* internal_memalign(malloc_state* m, uint64 alignment, uint64 bytes);

CCritSection* dlCS;

// 180061C00  code/platforms/win32/core/mem/memmngprivateplatform.h
void Init() {
    static CCritSection s_sc;
    dlCS = &s_sc;
}

// 18005F1F0  code/platforms/win32/core/mem/memmngprivateplatform.h
void* MallocAligned(uint32 iSize, uint32 uAlign) {
    dlCS->Lock();
    void* p = uAlign <= 16 ? dlmalloc(iSize) : internal_memalign(&_gm_, uAlign, iSize);
    dlCS->Unlock();
    return p;
}

// 18005F250  code/platforms/win32/core/mem/memmngprivateplatform.h
void Free(void* pData) {
    if (!pData)
        return;
    dlCS->Lock();
    dlfree(pData);
    dlCS->Unlock();
}

// 18005F290  code/platforms/win32/core/mem/memmngprivateplatform.h
unsigned int MSize(void* pData) {
    if (!pData)
        return 0;
    dlCS->Lock();
    // dlmalloc_usable_size: a mapped block has neither bit set and one more word of overhead
    const malloc_chunk* chunk = (malloc_chunk*)((char*)pData - sizeof(malloc_chunk));
    uint64 size = 0;
    if ((chunk->head & (PINUSE_BIT | CINUSE_BIT)) != PINUSE_BIT) {
        uint64 overhead = chunk->head & (PINUSE_BIT | CINUSE_BIT) ? 8 : 16;
        size = (chunk->head & ~(PINUSE_BIT | CINUSE_BIT | FLAG4_BIT)) - overhead;
    }
    dlCS->Unlock();
    return (unsigned int)size;
}
}  // namespace MemMngLowLevelAlloc
