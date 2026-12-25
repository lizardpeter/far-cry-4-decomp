// The computer's hardware as the game wants to know it, from Windows itself (docs/hardware.md).
#pragma once
#include "external/gear/systemdetection.h"

// Each part is read when it is first asked for. Everything handed out stays valid until the next HardwareForget.
Gear::SystemDetection::Hardware* HardwareGet();
void HardwareForget();  // monitors come and go: the next questions are answered anew

// The game's scale for its first graphics settings, 1 (low) to 5 (highest), by what the card has of its own memory.
float HardwareScoreGpu(uint64 dedicatedMemory);
