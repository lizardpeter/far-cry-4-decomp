#include "video/bink_audio.h"
#include "video/bits.h"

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
    for (int k = 0; k < m_size; ++k) {
        double full = 2 * kPi * k / m_size, quarter = kPi * k / (2 * m_size);
        m_turn[k][0] = (float)cos(full);
        m_turn[k][1] = (float)sin(full);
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

// The inverse cosine transform, through a complex transform of the same length whose even results come in order and whose
// odd ones come backwards.
void BinkAudio::Transform(float* values) {
    float z[kMostFrame][2];
    unsigned int shift = 0;
    while (1 << shift < m_size)
        ++shift;
    for (int k = 0; k < m_size; ++k) {
        unsigned int at = 0;
        for (unsigned int b = 0; b < shift; ++b)
            at |= (k >> b & 1) << (shift - 1 - b);
        z[at][0] = values[k] * m_half[k][0];
        z[at][1] = values[k] * m_half[k][1];
    }
    for (int step = 1; step < m_size; step *= 2)
        for (int j = 0; j < step; ++j) {
            const float* w = m_turn[j * (m_size / (2 * step))];
            for (int i = j; i < m_size; i += 2 * step) {
                float *a = z[i], *b = z[i + step];
                float re = b[0] * w[0] - b[1] * w[1], im = b[0] * w[1] + b[1] * w[0];
                b[0] = a[0] - re;
                b[1] = a[1] - im;
                a[0] += re;
                a[1] += im;
            }
        }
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
