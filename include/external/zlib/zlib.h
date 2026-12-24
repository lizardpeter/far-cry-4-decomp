// zlib 1.2.3 (partial): what is used of it.
#pragma once
#include "fc4.h"

#define ZLIB_VERSION "1.2.3"

enum { Z_NO_FLUSH = 0, Z_FINISH = 4 };
enum { Z_OK = 0, Z_STREAM_END = 1, Z_BUF_ERROR = -5 };
enum { Z_DEFAULT_COMPRESSION = -1 };

struct z_stream {
    const unsigned char* next_in;
    unsigned int avail_in;
    unsigned long total_in;
    unsigned char* next_out;
    unsigned int avail_out;
    unsigned long total_out;
    char* msg;
    void* state;
    void* (*zalloc)(void* opaque, unsigned int items, unsigned int size);
    void (*zfree)(void* opaque, void* address);
    void* opaque;
    int data_type;
    unsigned long adler;
    unsigned long reserved;
};
FC4_SIZE(z_stream, 0x58);

extern "C" {
int inflateInit_(z_stream* stream, const char* version, int stream_size);
int inflateInit2_(z_stream* stream, int windowBits, const char* version, int stream_size);
int inflate(z_stream* stream, int flush);
int inflateEnd(z_stream* stream);
int deflateInit_(z_stream* stream, int level, const char* version, int stream_size);
int deflate(z_stream* stream, int flush);
int deflateEnd(z_stream* stream);
}
#define inflateInit(stream) inflateInit_((stream), ZLIB_VERSION, sizeof(z_stream))
#define inflateInit2(stream, windowBits) inflateInit2_((stream), (windowBits), ZLIB_VERSION, sizeof(z_stream))
#define deflateInit(stream, level) deflateInit_((stream), (level), ZLIB_VERSION, sizeof(z_stream))
