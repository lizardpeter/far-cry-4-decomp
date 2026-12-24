#include "input/sensitivity.h"
#include "code/game/pawn/pawn.h"
#include "runtime/settings.h"

constexpr double DEGREES_PER_COUNT = 0.0066;  // Modern Warfare 2019's, at sensitivity 1

double GetAimDownSightsShare(CWeapon* weapon) {
    double share = weapon->GetIronsightFOV().m_fovOverrideTransitionPercent;
    return share <= 0.0 ? 0.0 : share >= 1.0 ? 1.0 : share;
}

double GetAimDownSightsShare(CPawn* pawn) {
    CGadget* gadget = pawn->GetInventoryView()->GetEquippedGadget();
    if (gadget && gadget->GetProperties()->GetCategory() == CNoCaseStringID(0x2D75C554))  // "binoculars"
        return 1.0;
    CWeapon* weapon = pawn->GetInventoryView()->GetEquippedWeapon();
    return weapon ? GetAimDownSightsShare(weapon) : 0.0;
}

double GetMouseDegreesPerCount(double aimDownSightsShare) {
    // By way of decimal: the setting 1.1 is meant, not the float nearest to it.
    auto exact = [](float setting) { return (double)(long long)((double)setting * 1e6 + 0.5) * 1e-6; };
    return exact(g_settings.sensitivity) * DEGREES_PER_COUNT *
           (1.0 + (exact(g_settings.ads_sensitivity) - 1.0) * aimDownSightsShare);
}
