// For what the original moves by a share of the distance each frame. The shares were chosen for the consoles' 30 frames a
// second (CTimer starts with that frame time too); this gives the share for a frame of another length, so that a second
// leads to the same place.
#pragma once
#include "fc4.h"

FC4_CRT double exp(double x);

// How many thirtieths of a second of game time end within this frame: for what the original counts in frames (timer.cpp).
extern int g_thirtiethsOfFrame;

// `share` has to be a constant: the logarithm is taken by the compiler.
__forceinline float ShareForFrame(double share, float deltaTime) {
    return (float)(1.0 - exp(30.0 * __builtin_log(1.0 - share) * deltaTime));
}
