// Linux microbenchmarks. Run with python3 tests/simd/run.py --bench.
// The reference for the matrix is the four-lane fallback. The pipeline test
// compares transient slot selection only, without the lock or Vulkan driver.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include "code/core/math/transforms.cpp"
#include "vulkan/pipeline_slot.h"
#include "vulkan/upload_rows.h"
#include "video/bink1_video.cpp"

void* VideoAlloc(unsigned long long n) { return std::calloc(1, n); }
void VideoFree(void* p) { std::free(p); }

template<class Work>
static void Measure(const char* label, int count, Work work) {
    using Clock = std::chrono::steady_clock;
    double times[2][7];
    for (int trial = 0; trial < 7; ++trial)
        for (int pass = 0; pass < 2; ++pass) {
            int mode = pass ^ (trial & 1);
            Simd::avx2 = mode;
            auto start = Clock::now();
            for (int i = 0; i < count; ++i) {
                __asm__ volatile("" ::: "memory");
                work(i);
            }
            times[mode][trial] = std::chrono::duration<double, std::nano>(Clock::now() - start).count() / count;
        }
    for (auto& group : times)
        std::sort(group, group + 7);
    std::printf("%s (ns) baseline %.2f AVX2 %.2f ratio %.2fx\n", label, times[0][3], times[1][3], times[0][3] / times[1][3]);
}

int main() {
    if (!Simd::HasAVX2())
        return 0;
    std::mt19937 rng(237);
    Matrix a, b, out;
    for (auto* m : {&a, &b})
        for (auto& row : m->m)
            row = {float(rng()), float(rng()), float(rng()), float(rng())};
    Measure("4x4 product", 100000, [&](int) { Product(out, a, b); });

    unsigned key[22];
    for (auto& v : key) v = rng();
    volatile unsigned slot;
    Measure("pipeline slot", 100000, [&](int i) {
        key[0] = i;
        if (Simd::avx2)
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
    unsigned char src[320*32] = {}, dest[320*32];
    for (unsigned bytes : {32, 64, 96, 128}) {
        char name[40];
        std::snprintf(name, sizeof(name), "32 padded rows of %u bytes", bytes);
        Measure(name, 5000, [&](int) { UploadRows::Copy(dest, src, bytes, 32, 1, 320, 0); });
    }
    short coefficients[64];
    unsigned char pixels[64];
    for (auto& value : coefficients) value = short(rng() % 1024);
    Measure("8x8 inverse", 10000, [&](int) { Inverse(coefficients, kIntraQuant, pixels); });
}
