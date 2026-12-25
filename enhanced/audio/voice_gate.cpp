#include "audio/voice_gate.h"
#include "audio/voice_codec.h"

// 10 log10(x), to a tenth of a dB, without the C library
static float Decibels(float x) {
    union {
        float f;
        unsigned int i;
    } u = {x};
    float e = (float)((int)(u.i >> 23) - 127);
    u.i = (u.i & 0x7FFFFF) | 0x3F800000;
    float log2 = e + (-0.33582878f * u.f + 2.0f) * u.f - 1.65871022f;
    return 3.0103f * log2;
}

bool VoiceGate::Speaks(const float* samples) {
    const float kAbove = 9;                // dB over the room
    const float kQuiet = -65;              // dB below full scale: nothing under this is a voice
    const float kUp = 4 * 0.02f;           // dB a frame: how fast the room may get louder; it gets quieter at once
    const int kAfter = 20;                 // 0.4 s
    const float kHighPass = 0.013f;        // 100 Hz
    float energy = 0;
    for (int i = 0; i < kVoiceFrame; ++i) {
        m_low += kHighPass * (samples[i] - m_low);
        float v = samples[i] - m_low;
        energy += v * v;
    }
    float level = Decibels(energy / kVoiceFrame + 1e-10f);
    if (!m_known || level < m_floor)
        m_floor = level;
    else
        m_floor += kUp;
    m_known = true;
    if (level > m_floor + kAbove && level > kQuiet)
        m_after = kAfter;
    else if (m_after)
        --m_after;
    return m_after > 0;
}
