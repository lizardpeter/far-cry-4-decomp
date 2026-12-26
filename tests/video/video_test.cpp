// Decodes the files that make.cpp has made: prints a checksum of all pictures, then damages the file in every way it can
// think of and decodes that too, for the sanitizers to look at.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

#include "video/bink1_video.h"
#include "simd/cpu.h"
#include "video/bink2_video.h"
#include "video/bink_audio.h"
#include "video/bink_file.h"

void* VideoAlloc(unsigned long long size) { return calloc(1, size); }
void VideoFree(void* memory) { free(memory); }
typedef std::vector<unsigned char> Bytes;

static int g_failures;
static void Check(bool ok, const char* what) {
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    g_failures += !ok;
}

// The packet gets memory of its own, with only the 8 bytes behind it that the decoder asks for.
static bool Decode(Bink1Video& video, const unsigned char* packet, unsigned int size) {
    Bytes copy(packet, packet + size);
    copy.resize(size + 8, 0xFF);
    return video.Decode(copy.data(), size);
}

static unsigned int Pictures(const Bytes& data, int& damaged) {
    BinkFile file;
    damaged = 0;
    if (data.size() < BinkFile::kHead || !file.ReadHead(data.data()) || BinkFile::kHead + file.TableSize() > data.size()
        || !file.ReadTable(data.data() + BinkFile::kHead) || file.size > data.size() || file.width > 256 || file.height > 256) {
        damaged = -1;
        return 0;
    }
    Bink1Video video;
    video.Start(file.width, file.height, (file.flags & BinkFile::kAlpha) != 0);
    unsigned int sum = 2166136261u;
    for (unsigned int f = 0; f < file.frames; ++f) {
        const unsigned char *sound[BinkFile::kMostTracks], *picture;
        unsigned int sizes[BinkFile::kMostTracks], size;
        if (!file.Split(data.data() + file.FrameStart(f), file.FrameSize(f), sound, sizes, picture, size)) {
            ++damaged;
            video.Repeat();
            continue;
        }
        damaged += !Decode(video, picture, size);
        for (int i = 0; i < (file.flags & BinkFile::kAlpha ? 4 : 3); ++i) {
            const VideoPlane& p = video.Plane(i);
            for (int k = 0; k < p.stride * p.height; ++k)
                sum = (sum ^ p.pixels[k]) * 16777619u;
        }
    }
    video.Stop();
    return sum;
}

// Random packets of Bink 2: the pictures are noise, but always the same, and nothing is read or written that shouldn't be.
static void Second() {
    std::mt19937 random(11);
    unsigned int sum = 2166136261u;
    for (int round = 0; round < 120; ++round) {
        static const int kSizes[4][2] = {{32, 32}, {96, 64}, {160, 112}, {33, 200}};
        Bink2Video video;
        if (!video.Start(kSizes[round % 4][0], kSizes[round % 4][1]))
            return Check(false, "Bink 2 starts");
        for (int f = 0; f < 6; ++f) {
            Bytes packet(16 + random() % 6000);
            for (auto& b : packet)
                b = (unsigned char)(round % 3 ? random() : random() & random());
            static const unsigned int kFlags[4] = {0x2018, 0xE000, 0x20FF, 0x22000};
            unsigned int head[2] = {kFlags[random() % 4], round % 5 ? (unsigned int)(random() % packet.size()) & ~3u : (unsigned int)random()};
            memcpy(packet.data(), head, 8);
            const unsigned int size = (unsigned int)packet.size();
            packet.resize(size + 8, 0xFF);
            video.Decode(packet.data(), size, !f);
            for (int i = 0; i < 3; ++i) {
                const VideoPlane& p = video.Plane(i);
                for (int k = 0; k < p.stride * p.height; ++k)
                    sum = (sum ^ p.pixels[k]) * 16777619u;
            }
        }
        video.Stop();
    }
    Bink2Video small;
    Check(!small.Start(64, 16), "pictures too low for its vectors are refused");
    small.Stop();
    printf("Bink 2: %08x\n", sum);
    Check(sum == 0x6b52aefeu, "random packets give the same pictures as when the decoder equalled the original on 11,676 real ones");
}

static std::vector<float> g_sound;
static int g_channels;
static void Take(void*, const float* samples, int frames) { g_sound.insert(g_sound.end(), samples, samples + frames * g_channels); }

static void Sound() {
    std::mt19937 random(7);
    static BinkAudio audio;
    Check(!audio.Start(44100, 0x6000), "sound of the older kind is refused");
    const bool compare = Simd::HasAVX2();
    static BinkAudio reference;
    bool bounded = true, length = true, identical = true;
    for (unsigned int kind : {0x3000u, 0x1000u})
        for (unsigned int rate : {48000u, 44100u, 32000u, 22050u, 11025u}) {
            audio.Start(rate, kind);
            reference.Start(rate, kind);
            g_channels = audio.Channels();
            for (int round = 0; round < 40; ++round) {
                unsigned int size = 8 + random() % 4000, want = audio.BlockFrames() * g_channels * 2 * (1 + random() % 3);
                Bytes packet(size + 8);
                for (auto& b : packet)
                    b = (unsigned char)random();
                memcpy(packet.data(), &want, 4);
                g_sound.clear();
                Simd::wide = compare;
                audio.Decode(packet.data(), size, Take, nullptr);
                if (compare) {
                    std::vector<float> result;
                    result.swap(g_sound);
                    Simd::wide = false;
                    reference.Decode(packet.data(), size, Take, nullptr);
                    identical = identical && result.size() == g_sound.size()
                                && (result.empty() || !memcmp(result.data(), g_sound.data(), result.size() * sizeof(float)));
                    Simd::wide = true;
                    g_sound.swap(result);
                }
                length = length && g_sound.size() * 2 <= want;
                for (float v : g_sound)
                    bounded = bounded && v >= -1 && v <= 1;
            }
        }
    if (compare)
        Check(identical, "AVX2 and scalar audio agree bit for bit across rates, channels and overlap");
    Check(length, "damaged sound isn't longer than it says");
    Check(bounded, "nor louder than there is");

    // One coefficient, the 100th, which is a cosine of 100 half waves in a block of 2048.
    audio.Start(48000, 0x1000);
    g_channels = 1;
    Bytes packet(4096);
    unsigned int at = 32, want = 2 * audio.BlockFrames();
    memcpy(packet.data(), &want, 4);
    auto put = [&](unsigned int value, int bits) {
        for (int i = 0; i < bits; ++i, ++at)
            packet[at / 8] |= (i < 32 ? value >> i & 1 : 0) << (at % 8);
    };
    put(0, 2 + 2 * 29);
    for (int i = 0; i < 25; ++i)
        put(40, 8);
    for (int i = 2; i < 2048; i += 8) {
        put(0, 1);
        bool here = i <= 100 && 100 < i + 8;
        put(here ? 10 : 0, 4);
        for (int k = i; here && k < i + 8; ++k) {
            put(k == 100 ? 1000 : 0, 10);
            if (k == 100)
                put(0, 1);
        }
    }
    g_sound.clear();
    audio.Decode(packet.data(), at / 8 + 1, Take, nullptr);
    double most = 0, step = 1000 * exp(40 * 0.15289164787221953823) * 2 / (sqrt(2048.) * 32768);
    for (size_t n = 0; n < g_sound.size(); ++n)
        most = fmax(most, fabs(g_sound[n] - step * cos(M_PI * (2. * n + 1) * 100 / 4096)));
    Check(g_sound.size() == 1920 && most < 1e-5, "a coefficient becomes its cosine");
}

int main(int count, char** arguments) {
    for (int i = 1; i + 1 < count; i += 2) {
        FILE* in = fopen(arguments[i], "rb");
        Bytes data(1 << 22);
        data.resize(fread(data.data(), 1, data.size(), in));
        fclose(in);
        int damaged;
        Simd::wide = false;
        unsigned int sum = Pictures(data, damaged);
        if (Simd::HasAVX2()) {
            Simd::wide = true;
            int error;
            Check(Pictures(data, error) == sum && !error, "AVX2 matches the baseline pictures");
        }
        printf("%s: %08x\n", arguments[i], sum);
        Check(!damaged && sum == strtoul(arguments[i + 1], nullptr, 16), "the pictures are those that the original library makes");

        std::mt19937 random(i);
        int refused = 0, noticed = 0;
        for (int round = 0; round < 60; ++round) {
            Bytes bad = data;
            const unsigned int from = round % 4 == 0 ? 0 : 1024;
            for (int k = 1 << round % 8; k; --k) {
                unsigned int at = from + random() % (unsigned int)(from ? bad.size() - from : 64);
                bad[at] = round % 3 ? (unsigned char)random() : bad[at] ^ (1 << random() % 8);
            }
            if (round % 5 == 4)
                bad.resize(random() % bad.size());
            Pictures(bad, damaged);
            refused += damaged < 0;
            noticed += damaged > 0;
        }
        printf("      of 60 damaged copies %d were refused, %d had damage that was noticed\n", refused, noticed);
    }
    Second();
    Sound();
    printf("%d failure(s)\n", g_failures);
    return g_failures != 0;
}
