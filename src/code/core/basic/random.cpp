// code/core/basic/random.cpp
#include "code/core/basic/random.h"

// 182C969D8  random.cpp:5. Seeded from the clock at start-up.
FC4_STATIC(UniformRandom, globalRandom);

// 180003E90  random.cpp:8
void ndRandSeed(uint32 seed) { globalRandom.SetSeed(seed); }

// random.cpp:13. In the Xbox 360 builds only; nothing in the PC prototype uses it.
void ndRandForceSeed(uint32 seed) { globalRandom.ForceSeed(seed); }

// 180001CF0  random.cpp:19
uint32 ndRandGetSeed() { return globalRandom.GetSeed(); }

// 180001D00  random.cpp:24
uint32 ndRandUInt() { return globalRandom.GetUInt(); }

// 180001D20  random.cpp:29
uint32 ndRandU32() { return globalRandom.GetU32(); }

// 180003EC0  random.cpp:34
float ndRandFloat() { return globalRandom.GetFloat(); }
