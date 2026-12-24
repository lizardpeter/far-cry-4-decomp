#include "code/core/mem/memmng.h"
#include "code/core/thread/critsection.h"

extern "C" int lzo1x_decompress(const unsigned char* src, uint64 srcLen, unsigned char* dst, uint64* dstLen, void* workMem);

// external/lzma: 0 is success. `margin` is how far in front of the input the output may write.
int LzmaDecodeInPlace(unsigned char* dest, uint64* destLen, const unsigned char* src, uint64 srcLen,
                      const unsigned char* props, unsigned int propsSize, unsigned int margin, unsigned char* workMem,
                      unsigned int workMemSize);

enum { kLzmaPropsSize = 5 };  // our name

// 180001340  code/core/basic/decompress.cpp:22
bool LZMA_DecompressInPlace(void* destStart, uint32 uncompressedSize, void* compressedStart, uint32 compressedSize,
                            void* workMem, uint32 workMemSize) {
    uint64 destLen = uncompressedSize;
    if (compressedSize < kLzmaPropsSize + 1)
        return false;

    // The margin comes first, 7 bits to a byte, in 4 at most; the last byte may use all 8.
    const unsigned char* p = (const unsigned char*)compressedStart;
    uint32 margin = *p++;
    if (margin >= 0x80) {
        margin += (*p++ << 7) - 0x80;
        if (margin >= 0x4000) {
            margin += (*p++ << 14) - 0x4000;
            if (margin >= 0x200000)
                margin += (*p++ << 21) - 0x200000;
        }
    }
    uint32 size = compressedSize - (uint32)(p - (const unsigned char*)compressedStart);
    if (margin > size)
        return false;
    return LzmaDecodeInPlace((unsigned char*)destStart, &destLen, p + kLzmaPropsSize, (uint64)size - kLzmaPropsSize, p,
                             kLzmaPropsSize, size - margin - kLzmaPropsSize, (unsigned char*)workMem, workMemSize) == 0;
}

FC4_EXTERN_STATIC(CCritSection, lzoCriticalSection);
FC4_EXTERN_STATIC(void*, lzoTempBuffer);

// 180006290  code/core/basic/decompress.cpp
bool LZO_DecompressInPlace(void* destStart, uint32 uncompressedSize, void* compressedStart, uint32 compressedSize) {
    lzoCriticalSection.Lock();
    if (!lzoTempBuffer)
        lzoTempBuffer = CMemMng::NMalloc(0x4000000, 0);
    memcpy(lzoTempBuffer, compressedStart, compressedSize);  // not held to the buffer's size
    uint64 destLen = uncompressedSize;
    int result = lzo1x_decompress((const unsigned char*)lzoTempBuffer, compressedSize, (unsigned char*)destStart, &destLen,
                                  nullptr);
    if (destLen != uncompressedSize) {
        lzoCriticalSection.Unlock();
        return false;
    }
    lzoCriticalSection.Unlock();
    return result == 0;
}
