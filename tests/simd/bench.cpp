// Linux microbenchmarks. Run with python3 tests/simd/run.py --bench.
// The reference for the matrix is the four-lane fallback. The pipeline test
// compares transient slot selection only, without the lock or Vulkan driver.
#define FC4_SIMD_COMPARE 1
#include <algorithm>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include "code/core/math/transforms.cpp"
#include "simd/occlusion.h"
#include "simd/vertex_bounds.h"
#include "vulkan/pipeline_slot.h"
#include "vulkan/upload_rows.h"
#include "video/bink1_video.cpp"

void* VideoAlloc(unsigned long long n) { return std::calloc(1, n); }
void VideoFree(void* p) { std::free(p); }

// A memory clobber alone does not keep writes to a non-escaping local alive.
template<class T>
static inline void Consume(const T& result) {
    __asm__ volatile("" : : "m"(result) : "memory");
}

template<class Work>
static void Measure(const char* label, int count, Work work) {
    auto cpuNs = [] {
        timespec t;
        if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t))
            std::abort();
        return t.tv_sec * 1000000000LL + t.tv_nsec;
    };
    double times[2][7];
    for (int trial = 0; trial < 7; ++trial)
        for (int pass = 0; pass < 2; ++pass) {
            int mode = pass ^ (trial & 1);
            Simd::wide = mode;
            auto start = cpuNs();
            for (int i = 0; i < count; ++i) {
                __asm__ volatile("" ::: "memory");
                work(i);
            }
            times[mode][trial] = double(cpuNs() - start) / count;
        }
    for (auto& group : times)
        std::sort(group, group + 7);
    std::printf("%s (ns) baseline %.2f AVX2 %.2f ratio %.2fx\n", label, times[0][3], times[1][3], times[0][3] / times[1][3]);
}

int main() {
    if (!Simd::HasAVX2())
        return 0;
    std::mt19937 rng(237);
    unsigned first[Occlusion::Count], second[Occlusion::Count], depth[Occlusion::Count];
    unsigned low[Occlusion::Tiles], high[Occlusion::Tiles];
    for (auto& v : first) v = rng();
    for (auto& v : second) v = rng();
    Measure("two depth buffers plus tile ranges", 1000, [&](int) {
        __asm__ volatile("" : "+m"(first), "+m"(second));
        Occlusion::Run(first, second, depth, low, high);
        Consume(depth);
        Consume(low);
        Consume(high);
    });
    alignas(32) float points[4096];
    for (auto& v : points) v = float(int(rng())) * 0.00001f;
    for (int count : {64, 128, 256, 1024}) {
        char name[48];
        for (int stride : {12, 16}) {
            if (stride == 12 && count < 128) continue;
            std::snprintf(name, sizeof(name), "%d vertices at stride %d", count, stride);
            Measure(name, 2000000 / count, [&](int) {
                __asm__ volatile("" : "+m"(points));
                auto box = stride == 12 ? VertexBounds::Strided(points, count, 12) : VertexBounds::Vectors(points, count);
                Consume(box);
            });
        }
    }
    Matrix a, b, out;
    for (auto* m : {&a, &b})
        for (auto& row : m->m)
            row = {float(rng()), float(rng()), float(rng()), float(rng())};
    Measure("4x4 product", 500000, [&](int) {
        // Both inputs may change between calls. In particular, the inlined
        // baseline must not hoist its arithmetic out of the timed loop.
        __asm__ volatile("" : "+m"(a), "+m"(b));
        Product(out, a, b);
        Consume(out);
    });

    unsigned key[22];
    for (auto& v : key) v = rng();
    volatile unsigned slot;
    Measure("pipeline slot", 500000, [&](int i) {
        key[0] = i;
        if (Simd::wide)
            slot = PipelineSlot::Hash88(key) & 32767;
        else {
            unsigned long long hash = 14695981039346656037ull;
            for (unsigned v : key) {
                hash = (hash ^ v) * 1099511628211ull;
                hash ^= hash >> 32;
            }
            slot = (hash ? hash : 1) & 32767;
        }
    });
    (void)slot;
    unsigned char src[320*32] = {}, dest[320*32] = {};
    for (unsigned bytes : {32, 64, 96, 128}) {
        char name[40];
        std::snprintf(name, sizeof(name), "32 padded rows of %u bytes", bytes);
        Measure(name, 30000, [&](int) {
            __asm__ volatile("" : "+m"(src));
            UploadRows::Copy(dest, src, bytes, 32, 1, 320, 0);
            Consume(dest);
        });
    }
    short coefficients[64];
    unsigned char pixels[64];
    for (auto& value : coefficients) value = short(rng() % 1024);
    Measure("8x8 inverse", 30000, [&](int) {
        __asm__ volatile("" : "+m"(coefficients));
        Inverse(coefficients, kIntraQuant, pixels);
        Consume(pixels);
    });
}
