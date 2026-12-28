// P0050 to P0053, the late latch: the view is turned by the mouse movement that arrived while the frame waited for the
// render thread, just before the renderer makes anything of it. docs/late-latch.md.
#pragma once
#include "code/core/math/matrix.h"

class CControlCamera;
class CPawn;
class CRenderView3dContext;
class CSceneCamera;

// Engine thread, in the frame's update: this camera shows `pawn`'s own view, which pitches about `pitchAxis` (world space).
void LateLatchNote(const CSceneCamera& camera, const ndVec_tpl<float, 3>& pitchAxis, CPawn& pawn);
// Engine thread, while the render thread is idle: what was noted belongs to the frame that is handed over now.
void LateLatchHandOver();

// With ticks (enhanced/tick) the notes are the ticks'. A frame shows the camera between the last two of them, and so with a part of the
// counts that the last one took: the rest and what came since is turned here. Engine thread.
void LateLatchEndTick();
void LateLatchForget();

// Render thread. False if `camera` isn't the noted one or nothing moved; otherwise its turned direction and up. The first
// call in a frame decides for all of it.
bool LateLatchTurn(const CSceneCamera& camera, ndVec_tpl<float, 3>& front, ndVec_tpl<float, 3>& up);
bool LateLatchIsPlayers(const CSceneCamera& camera);

// The simulation's cameras behind the drawn ones of this frame and the last, inverted depth, for the weapon and hands.
struct LateLatchView {
    const CControlCamera* camera;
    const CControlCamera* previous;
};
// Render thread, for every picture made of the player's camera: the camera as drawn, and as the simulation had it.
void LateLatchDrawn(const CControlCamera& drawn, const CControlCamera& simulated);
// False if this isn't a view with a turned camera in it, now or in the last frame.
bool LateLatchSimulatedView(const CRenderView3dContext& view, LateLatchView& simulated);

// `v` turned by `angle` radians about `axis`, of unit length
ndVec_tpl<float, 3> LateLatchRotate(const ndVec_tpl<float, 3>& v, const ndVec_tpl<float, 3>& axis, float angle);
