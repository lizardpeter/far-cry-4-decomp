#include "video/bink_audio.h"
#include "video/bits.h"
#include "simd/cpu.h"

#ifdef _WIN32
extern "C" {
__declspec(dllimport) double cos(double);
__declspec(dllimport) double sin(double);
__declspec(dllimport) double exp(double);
__declspec(dllimport) double sqrt(double);
}
#else
#include <math.h>
#endif

// Where the ear's bands end, in Hz.
static const unsigned short kBandEnds[24] = {100,  200,  300,  400,  510,  630,  770,  920,  1080, 1270, 1480,  1720,
                                             2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500};
static const unsigned char kRuns[16] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64};
static const double kPi = 3.14159265358979323846;

bool BinkAudio::Start(unsigned int rate, unsigned int flags) {
    if (!(flags & kTransformed) || rate < 1000 || rate > 192000)
        return false;
    m_rate = rate;
    m_channels = flags & kStereo ? 2 : 1;
    m_size = rate >= 44100 ? 2048 : rate >= 22050 ? 1024 : 512;
    m_first = true;
    const int half = (rate + 1) / 2;
    m_bands = 1;
    while (m_bands < 25 && half > kBandEnds[m_bands - 1])
        ++m_bands;
    m_ends[0] = 2;
    for (int i = 1; i < m_bands; ++i)
        m_ends[i] = (int)(kBandEnds[i - 1] * (unsigned int)m_size / half) & ~1;
    m_ends[m_bands] = m_size;
    for (int i = 0; i < 96; ++i)  // steps of 1.328 dB
        m_steps[i] = (float)(exp(i * 0.15289164787221953823) * 2 / (sqrt((double)m_size) * 32768));
    // Every stage uses a subset of the last stage's rotations. Store them
    // contiguously at [step, 2*step) so a butterfly group needs one load.
    const int last = m_size / 2;
    for (int j = 0; j < last; ++j) {
        double full = 2 * kPi * j / m_size;
        m_turn[last + j][0] = (float)cos(full);
        m_turn[last + j][1] = (float)sin(full);
    }
    for (int step = 1; step < last; step *= 2)
        for (int j = 0; j < step; ++j)
            for (int lane = 0; lane < 2; ++lane)
                m_turn[step + j][lane] = m_turn[last + j * (last / step)][lane];
    m_reverse[0] = 0;
    for (int k = 0; k < m_size; ++k) {
        if (k)
            m_reverse[k] = (m_reverse[k >> 1] >> 1) | ((k & 1) * last);
        double quarter = kPi * k / (2 * m_size);
        m_half[k][0] = (float)cos(quarter);
        m_half[k][1] = (float)sin(quarter);
    }
    return true;
}

// The coefficients of one channel. False if the packet is over.
bool BinkAudio::Channel(Bits& bits, float* to) {
    for (int i = 0; i < 2; ++i) {
        int power = (int)bits.Read(5) - 23;
        double v = bits.Read(23);
        for (; power < 0; ++power)
            v /= 2;
        for (; power > 0; --power)
            v *= 2;
        to[i] = (float)(bits.Read(1) ? -v : v) * m_steps[0];
    }
    float steps[26];
    for (int i = 0; i < m_bands; ++i) {
        unsigned int v = bits.Read(8);
        steps[i] = m_steps[v < 95 ? v : 95];
    }
    int band = 0;
    for (int i = 2; i < m_size;) {
        int end = i + 8 * (bits.Read(1) ? kRuns[bits.Read(4)] : 1);
        if (end > m_size)
            end = m_size;
        const unsigned int width = bits.Read(4);
        for (; i < end; ++i) {
            while (band + 1 < m_bands && i >= m_ends[band + 1])
                ++band;
            to[i] = width ? bits.Signed((int)bits.Read(width)) * steps[band] : 0;
        }
    }
    return true;
}

// Four independent complex butterflies. Stage lengths are powers of two,
// so after the two short stages there is no remainder or masked load.
__attribute__((target("avx2"))) static void WideStages(float (*z)[2], const float (*turn)[2], int size) {
    using Eight = float __attribute__((vector_size(32)));
    for (int step = 4; step < size; step *= 2)
        for (int base = 0; base < size; base += 2 * step)
            for (int j = 0; j < step; j += 4) {
                Eight a, b, w;
                __builtin_memcpy(&a, z + base + j, sizeof(a));
                __builtin_memcpy(&b, z + base + step + j, sizeof(b));
                __builtin_memcpy(&w, turn + step + j, sizeof(w));
                const Eight real = __builtin_shufflevector(b, b, 0, 0, 2, 2, 4, 4, 6, 6) * w;
                const Eight imag = __builtin_shufflevector(b, b, 1, 1, 3, 3, 5, 5, 7, 7)
                                 * __builtin_shufflevector(w, w, 1, 0, 3, 2, 5, 4, 7, 6);
                const Eight rotated = __builtin_shufflevector(real - imag, real + imag, 0, 9, 2, 11, 4, 13, 6, 15);
                b = a - rotated;
                a += rotated;
                __builtin_memcpy(z + base + j, &a, sizeof(a));
                __builtin_memcpy(z + base + step + j, &b, sizeof(b));
            }
}

// The inverse cosine transform, through a complex transform of the same length whose even results come in order and whose
// odd ones come backwards.
void BinkAudio::Transform(float* values) {
    float z[kMostFrame][2];
    for (int k = 0; k < m_size; ++k) {
        const int at = m_reverse[k];
        z[at][0] = values[k] * m_half[k][0];
        z[at][1] = values[k] * m_half[k][1];
    }
    const int limit = Simd::wide ? 4 : m_size;
    for (int step = 1; step < limit; step *= 2)
        for (int j = 0; j < step; ++j) {
            const float* w = m_turn[step + j];
            for (int i = j; i < m_size; i += 2 * step) {
                float *a = z[i], *b = z[i + step];
                float re = b[0] * w[0] - b[1] * w[1], im = b[0] * w[1] + b[1] * w[0];
                b[0] = a[0] - re;
                b[1] = a[1] - im;
                a[0] += re;
                a[1] += im;
            }
        }
    if (Simd::wide)
        WideStages(z, m_turn, m_size);
    for (int n = 0; n < m_size / 2; ++n) {
        values[2 * n] = z[n][0];
        values[2 * n + 1] = z[m_size - 1 - n][0];
    }
}

void BinkAudio::Decode(const unsigned char* packet, unsigned int size, void (*out)(void*, const float*, int), void* user) {
    if (size < 4)
        return;
    const unsigned int bytes = packet[0] | packet[1] << 8 | packet[2] << 16 | (unsigned int)packet[3] << 24;
    unsigned int left = bytes / 2 / m_channels;  // the size as 16-bit samples
    Bits bits(packet, size);
    bits.Skip(32);
    const int overlap = m_size / 16, frames = BlockFrames();
    while (left && bits.Position() < size * 8) {
        bits.Skip(2);  // which transform: always the cosine
        for (int c = 0; c < m_channels; ++c)
            Channel(bits, m_block[c]);
        bits.AlignWord();
        for (int c = 0; c < m_channels; ++c) {
            float* v = m_block[c];
            Transform(v);
            for (int i = 0; i < m_size; ++i)  // the library works with 16 bits from here on, so it cuts what is too loud before it blends
                v[i] = v[i] > 32767.f / 32768 ? 32767.f / 32768 : v[i] < -1 ? -1 : v[i];
            for (int i = 0; i < overlap; ++i) {
                if (!m_first) {
                    float in = (float)(i * m_channels + c) / (overlap * m_channels);
                    v[i] = v[i] * in + m_tail[c][i] * (1 - in);
                }
                m_tail[c][i] = v[frames + i];
            }
            for (int i = 0; i < frames; ++i)
                m_samples[i * m_channels + c] = v[i];
        }
        m_first = false;
        const int n = (unsigned int)frames < left ? frames : (int)left;
        out(user, m_samples, n);
        left -= n;
    }
}
