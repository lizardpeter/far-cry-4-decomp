// g++ -std=c++17 -O2 -ffp-contract=off -Ienhanced tests/audio/downmix_test.cpp -o mix && ./mix
#include "audio/downmix.h"
#include "audio/stream.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using Mix = decltype(&Downmix::MixScalar);

static double Time(Mix mix, float* to, const float* from) {
    using Clock = std::chrono::steady_clock;
    constexpr int calls = 10000;
    auto start = Clock::now();
    for (int i = 0; i < calls; ++i)
        mix(to, from, kSoundBlock);
    return std::chrono::duration<double, std::nano>(Clock::now() - start).count() / calls;
}

int main() {
    if (!Downmix::HasAVX2()) {
        std::puts("AVX2 unavailable, skipping comparison");
        return 0;
    }
    std::mt19937 rng(413);
    std::uniform_real_distribution<float> sample(-2, 2);
    for (int frames = 0; frames <= kSoundBlock; ++frames) {
        for (int offset = 0; offset < 8; ++offset) {
            // End each allocation at the last sample so ASan catches tail overreads.
            std::vector<float> input(6 * frames + offset + 1);
            std::vector<float> expected(2 * frames + 8 - offset, 37);
            auto got = expected;
            for (auto& v : input)
                v = sample(rng);
            const float* from = input.data() + offset + 1;
            Downmix::MixScalar(expected.data() + 8 - offset, from, frames);
            Downmix::MixAVX2(got.data() + 8 - offset, from, frames);
            if (std::memcmp(got.data(), expected.data(), sizeof(float) * got.size())) {
                std::fprintf(stderr, "mismatch for %d frames at offset %d\n", frames, offset);
                return 1;
            }
        }
    }
    float from[6 * kSoundBlock], to[2 * kSoundBlock];
    for (auto& v : from)
        v = sample(rng);
    std::printf("Bitwise match. ns per %d frames, scalar %.1f, AVX2 %.1f\n", kSoundBlock,
                Time(Downmix::MixScalar, to, from), Time(Downmix::MixAVX2, to, from));
}
