#include "code/physics/physworld.h"
#include "runtime/enhanced.h"

FC4_EXTERN_STATIC(float, g_minTickTime);

// P0032. 1804A5810
// Only the interpolation of the player's vehicle asks (1808E1F60). It shows the vehicle this long after the physics, to
// hide the rest; the rest is now under g_minTickTime, so 14 ms of delay on the vehicle and its camera can go.
float CPhysWorld::GetFixedStepTime() const { return g_minTickTime; }
