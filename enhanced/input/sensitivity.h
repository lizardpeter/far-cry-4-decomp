// How far a mouse count turns a view: g_settings.sensitivity * 0.0066 degrees, times g_settings.ads_sensitivity down
// the sights. Nothing else changes it (docs/sensitivity.md).
#pragma once
#include "fc4.h"

class CPawn;
class CWeapon;

constexpr double RADIANS_PER_DEGREE = 0.017453292519943295;

// 0 from the hip, 1 down the sights or through binoculars, between while the weapon moves there.
double GetAimDownSightsShare(CWeapon* weapon);
double GetAimDownSightsShare(CPawn* pawn);

// The counts in an action marked as the mouse's. A stick at rest can carry that mark (B0016): it is inside its dead zone, so
// what it reads before the dead zone is under 1, and no mouse moves by less than a count.
__forceinline double GetMouseCounts(float raw) { return raw >= 1.0f || raw <= -1.0f ? raw : 0.0; }

double GetMouseDegreesPerCount(double aimDownSightsShare);
