// code/core/math/perlinnoise.h (partial)
#pragma once
#include "fc4.h"

class CPerlinNoise {
public:
    // The sum of the octaves at x, about -1 to 1.
    float Get(float x);

    float m_frequency;
    float m_persistence;
    int m_nbOctave;
    int m_tmpOctaveSeed;
    uint32 m_uniRand;
    float m_transX;
    float m_transY;
    float m_transZ;
};
FC4_SIZE(CPerlinNoise, 0x20);
