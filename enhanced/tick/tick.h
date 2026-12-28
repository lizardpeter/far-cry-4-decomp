// P0167. The game goes on in ticks of a fixed length, `tick_rate` a second, however many frames are drawn: docs/fixed-tick.md.
//
// CXGame::Run begins each frame here, runs the ticks that are due, none or several, and has the scene drawn between the
// last two (blend.h). With tick_rate=0, and while the game is paused, one update a frame of the frame's length, as in the original.
#pragma once

namespace Ticks {
bool BeginFrame(int& due);  // waits for the frame's start. False: no ticks in this frame, but an update of its length
float GetBlend();           // the place between the last two ticks that the frame shows: 0 is the older one
double GetLength();         // seconds; 0 with tick_rate=0

// Around each tick, on the engine's thread
void Begin();
void End();
bool IsRunning();  // between the two
bool AreOn();      // this frame has ticks, even if none was due

// What the renderer has to know, since the clock counts ticks and not frames. The last two are false without ticks: then the clock is right.
void Show();                          // the engine's thread is about to have a frame drawn
void HandOver();                      // the render thread gets the scene of that frame; it is idle
bool GetDrawnLength(float& seconds);  // game time from the frame drawn before to this one. For the render thread
bool GetSeenSince(int& update);       // the clock's count at the last frame but one. For the engine's thread and its jobs
}  // namespace Ticks
