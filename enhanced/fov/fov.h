// The field of view the player asked for, in place of the game's own (docs/fov.md). All angles are radians, horizontal,
// of a 16:9 picture, as the game's; wider and narrower pictures keep the vertical one (CCameraHelper).
#pragma once
#include "fc4.h"

class CCameraComponent;

// The game's data and code are made for a hip field of view of 75 degrees.
static const float kGameFOV = 1.3089969f;

// The setting.
float GetPlayerFOV();
// What a field of view made for a hip of 75 degrees becomes: 75 the setting, narrower ones by the same factor as in
// MW2019, wider ones (vehicles, sprint, falling) less and less, so that they stay wider without turning over.
float WidenFOV(float fov);
// The same for aiming: MW2019's "Affected", which leaves strong scopes alone, or no change without ads_fov_affected.
// Binoculars zoom without steps, so for them the factor fades out instead of ending at the strong scopes.
float WidenZoomFOV(float fov, bool binoculars);
// Weapon and hands: half as much (as a factor on what they cover) as the world went from fov to shown.
float WidenNearFOV(float nearFov, float fov, float shown);
// Within what a projection can show, whatever was added.
float LimitFOV(float fov);

// The first-person view of this frame: what the game computed, which its own code goes on reading and blending from, and
// what is shown instead.
struct SPlayerView {
    const CCameraComponent* m_camera;
    bool m_inUse;  // whether the picture is this camera's
    float m_fov, m_nearFov;
    float m_shownFov, m_shownNearFov;
    // The game starts a blend by making the current field of view the base. That one is shown as it was.
    float m_blendFrom, m_blendFromShown;
    bool m_aiming, m_binoculars;  // what the zoom is for; kept while it fades out
};
extern SPlayerView g_playerView;
