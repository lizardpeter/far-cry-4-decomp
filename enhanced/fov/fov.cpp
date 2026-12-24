#include "fov/fov.h"
#include "runtime/settings.h"

FC4_CRT float tanf(float x);
FC4_CRT float atanf(float x);

static const float kDegree = 0.0174532925f;
static const float kStrongScope = 30.0f * kDegree;  // of a 4:3 picture
static const float kWidestEffect = 120.0f * kDegree;  // the widest field of view in the game's data
static const float kWidestShown = 130.0f * kDegree;   // what that becomes with the setting at 120
static const float kWidestSetting = 120.0f * kDegree;
static const float kWidestNear = 90.0f * kDegree;  // the widest in the game's data for weapon and hands

SPlayerView g_playerView;

float GetPlayerFOV() { return g_settings.fov == 75.0f ? kGameFOV : g_settings.fov * kDegree; }

// MW2019 scales angles of a 4:3 picture.
static float To43(float fov) { return atanf(tanf(fov * 0.5f) * 0.75f) * 2.0f; }
static float From43(float fov) { return atanf(tanf(fov * 0.5f) / 0.75f) * 2.0f; }

float WidenFOV(float fov) {
    const float player = GetPlayerFOV();
    if (player == kGameFOV)
        return fov;
    if (fov <= kGameFOV)
        return From43(To43(fov) * To43(player) / To43(kGameFOV));
    const float widest =
        kWidestEffect + (kWidestShown - kWidestEffect) * (player - kGameFOV) / (kWidestSetting - kGameFOV);
    return player + (fov - kGameFOV) * (widest - player) / (kWidestEffect - kGameFOV);
}

float WidenZoomFOV(float fov, bool binoculars) {
    if (!g_settings.ads_fov_affected || GetPlayerFOV() == kGameFOV)
        return fov;
    if (fov > kGameFOV)
        return WidenFOV(fov);
    const float narrow = To43(fov);
    if (narrow <= kStrongScope)
        return fov;
    float factor = To43(GetPlayerFOV()) / To43(kGameFOV);
    if (binoculars)
        factor = 1.0f + (factor - 1.0f) * (narrow - kStrongScope) / (To43(kGameFOV) - kStrongScope);
    return From43(narrow * factor);
}

float WidenNearFOV(float nearFov, float fov, float shown) {
    if (shown == fov)
        return nearFov;
    const float widest = nearFov > kWidestNear ? nearFov : kWidestNear;
    const float widened =
        atanf(tanf(nearFov * 0.5f) * __builtin_sqrtf(tanf(shown * 0.5f) / tanf(fov * 0.5f))) * 2.0f;
    return widened < widest ? widened : widest;
}

float LimitFOV(float fov) {
    const float narrowest = 1.0f * kDegree, widest = 160.0f * kDegree;
    return fov > narrowest ? (fov < widest ? fov : widest) : narrowest;  // not a number: narrowest
}
