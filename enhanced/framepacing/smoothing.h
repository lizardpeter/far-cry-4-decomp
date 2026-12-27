// P0165. For functions that end by moving a value a fixed share of the way each frame, and whose other work stays the original's:
// from the value before and after it follows where it was going, and so where it should be after a frame of this length.
#pragma once
#include "framepacing/framerate.h"

// `share` a constant: see ShareForFrame.
__forceinline float SmoothForFrame(float before, float after, double share, float deltaTime) {
    return before + (after - before) / (float)share * ShareForFrame(share, deltaTime);
}
