// code/core/basic/random.h (partial)
#pragma once
#include "fc4.h"

// Microsoft's rand(): a 32-bit linear congruential generator, 15 bits a step.
class UniformRandom {
public:
    static const uint32 RandMax = 0x7fff;

    UniformRandom() { SetSeed((uint32)_time64(nullptr)); }  // line 125
    explicit UniformRandom(uint32 seed) { SetSeed(seed); }

    // Runs the generator three times, so that near seeds (the clock) don't give near sequences.
    void SetSeed(uint32 seed) {
        m_seed = seed;
        Step();
        Step();
        Step();
    }
    void ForceSeed(uint32 seed) { m_seed = seed; }
    uint32 GetSeed() { return m_seed; }

    // [0, RandMax]
    uint32 GetUInt() {
        Step();
        return (m_seed >> 16) & RandMax;
    }
    // All 32 bits, from two steps: the first gives the low half, the second the high half.
    uint32 GetU32() {
        Step();
        uint32 low = m_seed >> 16;
        Step();
        return (m_seed & 0xffff0000) | low;
    }
    // [0, 1], both ends included
    float GetFloat() { return (float)GetUInt() * (1.0f / (float)RandMax); }

private:
    void Step() { m_seed = m_seed * 214013 + 2531011; }

    uint32 m_seed;
};

void ndRandSeed(uint32 seed);
void ndRandForceSeed(uint32 seed);
uint32 ndRandGetSeed();
uint32 ndRandUInt();
uint32 ndRandU32();
float ndRandFloat();
