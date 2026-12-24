#include "code/core/basic/decompress.h"
#include "code/core/mem/memmng.h"
#include "code/core/thread/critsection.h"
#include "external/zlib/zlib.h"

// external/lzma: 0 is success. `margin` is how far in front of the input the output may write.
int LzmaDecodeInPlace(unsigned char* dest, uint64* destLen, const unsigned char* src, uint64 srcLen,
                      const unsigned char* props, unsigned int propsSize, unsigned int margin, unsigned char* workMem,
                      unsigned int workMemSize);

// external/lzo: 0 is success.
extern "C" int lzo1x_decompress(const unsigned char* src, uint64 srcLen, unsigned char* dest, uint64* destLen, void* workMem);

enum { kLzmaPropsSize = 5 };  // our name
enum { kLzoTempBufferSize = 64 << 20 };  // our name
enum { kEdgeZlibError = 101, kEdgeZlibTempBufferSize = 0x10000 };  // our names

FC4_EXTERN_STATIC(unsigned char*, lzoTempBuffer);
FC4_EXTERN_STATIC(CCritSection, lzoCriticalSection);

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

// 180006290  its own unpacker wouldn't do it in place: the input is copied first
bool LZO_DecompressInPlace(void* destStart, uint32 uncompressedSize, void* compressedStart, uint32 compressedSize) {
    lzoCriticalSection.Lock();
    if (!lzoTempBuffer)
        lzoTempBuffer = (unsigned char*)CMemMng::NMalloc(kLzoTempBufferSize, 0);
    memcpy(lzoTempBuffer, compressedStart, compressedSize);
    uint64 size = uncompressedSize;
    int result = lzo1x_decompress(lzoTempBuffer, compressedSize, (unsigned char*)destStart, &size, nullptr);
    if (size != uncompressedSize) {
        lzoCriticalSection.Unlock();
        return false;
    }
    lzoCriticalSection.Unlock();
    return result == 0;
}

// 180067580  The format of Sony's Edge zlib: segments of one size, each a raw deflate stream. The input starts with 16 bytes,
// eight numbers of 16 bits: how many segments, their size in 16 bytes less one, and the packed sizes of the first six. The
// next eight sizes follow in the 16 bytes in front of the seventh segment, and so on. 0 is a segment that isn't packed. A
// segment is where its address modulo 16 is its output's. What is left at the end was never packed. Returns zlib's error or
// kEdgeZlibError.
int DecompressEdgeZlib(void* dest, unsigned int& destSize, const void* src, unsigned int srcSize, void* tempBuffer) {
    if (srcSize < 16)
        return kEdgeZlibError;
    unsigned char* to = (unsigned char*)dest;
    const unsigned char* from = (const unsigned char*)src;
    unsigned short sizes[8];
    memcpy(sizes, from, sizeof(sizes));
    const uint32 segmentCount = sizes[0];
    const uint32 segmentSize = (sizes[1] + 1) * 16;
    uint32 read = 16;
    uint32 written = 0;
    uint32 next = 2;
    if (segmentSize > kEdgeZlibTempBufferSize)
        return kEdgeZlibError;
    for (uint32 i = 0; i < segmentCount; i++) {
        if (next == 8) {
            if ((uint64)read + 16 > srcSize)
                return kEdgeZlibError;
            memcpy(sizes, from + read, sizeof(sizes));
            read += 16;
            next = 0;
        }
        uint32 packedSize = sizes[next++];
        uint32 size = segmentSize;
        if (i == segmentCount - 1 && destSize - written < segmentSize)
            size = destSize - written;
        if (packedSize == 0) {
            memmove(to + written, from + read, size);
            packedSize = size;
        } else {
            const unsigned char* segment = from + read;
            bool overlaps = segment < to ? segment + packedSize > to : to + written + size > segment;
            if (overlaps) {
                memcpy(tempBuffer, segment, packedSize);
                segment = (const unsigned char*)tempBuffer;
            }
            z_stream stream;
            stream.next_in = segment;
            stream.avail_in = packedSize;
            stream.next_out = to + written;
            stream.avail_out = size;
            stream.zalloc = nullptr;
            stream.zfree = nullptr;
            stream.opaque = nullptr;
            int error = inflateInit2(&stream, -15);
            if (error == Z_OK) {
                error = inflate(&stream, Z_FINISH);
                if (error == Z_STREAM_END) {
                    size = stream.total_out;
                    error = inflateEnd(&stream);
                } else {
                    inflateEnd(&stream);
                    if (error == Z_OK)
                        error = Z_BUF_ERROR;
                }
            }
            if (error != Z_OK)
                return error;
        }
        written += size;
        read += packedSize;
        while ((read & 15) != (written & 15))
            read++;
        if (written > destSize)
            return kEdgeZlibError;
    }
    if (written > destSize)
        return kEdgeZlibError;
    if (to + written != from + read) {
        uint32 left = destSize - written;
        if (left != srcSize - read)
            return kEdgeZlibError;
        memmove(to + written, from + read, left);
    }
    return 0;
}

// 180003440
bool EdgeZlib_DecompressInPlace(void* destStart, uint32 uncompressedSize, void* compressedStart, uint32 compressedSize) {
    unsigned int size = uncompressedSize;
    void* tempBuffer = CMemMng::NMalloc(kEdgeZlibTempBufferSize, 16);
    int result = DecompressEdgeZlib(destStart, size, compressedStart, compressedSize, tempBuffer);
    CMemMng::NFree(tempBuffer);
    return result == 0 && size == uncompressedSize;
}
