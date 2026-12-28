// P0168. What moves is drawn between its places at the last two ticks (docs/fixed-tick.md).
//
// Everything the renderer sees is a scene object, and every change to one goes to the original that the game keeps beside the
// renderer's copy. So nothing in the game is asked: after a tick the originals that were written to are looked through, and before a frame is
// handed over those that moved get a value in between. Before the next tick they get their own back.
#pragma once

class CSceneCamera;

// All on the engine's thread, while no tick runs.
namespace Blend {
void EndTick();         // the scene is as the tick left it
void Show(float share); // for the frame that is handed over next: 0 is the tick before the last, 1 the last
void Restore();         // the originals are the last tick's again
void Forget();          // and nothing is known of the ticks before

// Just after the hand-over: the renderer's copy of a camera, and how it lies: `share` of Show, or 1 if it is the last tick's (a cut)
const CSceneCamera* GetCamera(unsigned int index, float& share);
unsigned int GetCameraIndex(const CSceneCamera* original);  // ~0u: none
}  // namespace Blend
