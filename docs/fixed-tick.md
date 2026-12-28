# The fixed tick

P0167 to P0170, on by default: `tick_rate=120` in `fc4_enhanced.ini`, 0 for one update a frame as in the original. The game is
updated 120 times a second at every frame rate, and a frame shows it between the last two updates. Code: `enhanced/tick/`,
`enhanced/code/crygame/crygame.cpp`.

## Why

The original updates everything once a frame, as long as the last frame was. [frame-rate.md](frame-rate.md) has what
that changed and how it was made right, function by function. What such corrections can't reach is what depends on the length
of a step in itself: how stiff contacts and joints are in Havok, in which frame one thing hears of another. With a tick all of it is
the same at 30 and at 500 fps, and the same for everybody in a match. Those corrections stay: many of the original's shares are for 30
updates a second and would be as wrong at 120. With `tick_rate=0` they are all there is.

## A frame

`CXGame::Run` 181480740 ([frame-loop.md](frame-loop.md) has its steps):

1. Wait for the frame's start, then see how many ticks have ended since the last one: `CTimer::TakeDueTicks`.
2. Window messages.
3. For each of them steps 2 to 10 of the original, unchanged and in its order. None at a high frame rate in most frames, two in
   most at 60 fps. `CTimer::Update` counts exactly 1/120 s for each.
4. What moves is put between the last two ticks, and the frame is drawn.

- **Too slow.** A frame takes 12 ticks at most (0.1 s, the original's clamp). What is beyond that is left out, so the game slows down
  rather than fall further and further behind. In cinematics, which catch up, it is kept.
- **Paused**, as in the pause menu: one update a frame, as without ticks.
- **Slow motion**: as many ticks, each worth less game time.

## The input

A tick stands for 1/120 s that ends when it ends. `RawInput::SeeUntil` shows it the keys, buttons and mouse movement up to there and no
more, so two ticks in one frame don't share one frame's input. Within a tick, presses count from their own moment as before
([input.md](input.md)). The pad is read when the tick runs.

## What is drawn

Everything the renderer sees is one of the scene's objects (`CSceneObjectContainer`): the game writes to the original, the
renderer reads a copy, and `CSceneObjectManager::Synchronize` hands over what changed. So nothing in the game had to be asked. After a tick
`Blend::EndTick` looks through the originals that were written to; before a frame `Blend::Show` writes the values in between,
and before the next tick `Blend::Restore` puts the game's own back.

| Blended | How |
|---|---|
| Places and axes of all models (`CSceneTransform`) | in a line; the axes keep their lengths |
| Bones (`CSceneSkeleton`) | each matrix |
| Cameras: place, direction, field of view | yaw, pitch and roll for themselves, as a mouse turns them |
| The times that shaders animate by (`CSceneRendererConfig`) | |

- **Jumps.** What gets further in a tick than at 600 m/s was put there, and is shown there at once; for a camera 300 m/s, or a turn
  of more than 90 degrees.
- **Aiming isn't late.** The camera that is shown stands for a part of the mouse counts that the last tick took. The late latch
  ([late-latch.md](late-latch.md)) gets that part, and turns the view by the rest and by all that came since. So the view is where the
  newest mouse report puts it, with ticks or without.
- **Not blended:** lights, particles, decals, ropes, tracers and the HUD. They are drawn as the last tick left them, so at more than 120 fps
  they move 120 times a second, and up to 8 ms ahead of the rest.

## What counts drawn frames

The clock (`CTimer`) counts ticks now. Three places in the renderer took it for a clock of frames:

| Place | What went wrong with ticks | Now |
|---|---|---|
| `LodTransition::BeginFrame` 180237AC0: models dissolve between levels of detail in 0.8 s | Each drawn frame was worth one tick: at 3 fps a dissolve lasted half a minute, and dotted trees and sky piled up; at 240 fps it took half its time | P0169: the time since the last drawn frame |
| `CPostFxMotionBlurRenderer::CreateParametersProvider_Apply` 180295100 | Told a tick's length for the way of a frame | P0169, the same |
| `CDuniaSimulationRenderData::GetVisibilityInfo` 18028F280: is a tree in view, that is, drawn in the last two updates | Unseen in most ticks of a slow frame | P0170: in the last two drawn frames |

That time goes to the render thread together with the scene (`Ticks::HandOver`), because it draws while the next ticks run. All other users of the count of
updates (22 functions, found by their calls of `CTimer::GetFrameID` 1801C2630) are the game's own and right as they are.

## What it costs

- What moves is shown a tick late: 8.3 ms at 120, 16.7 at 60. The direction of the view isn't.
- The engine thread does 120 updates a second, twice as many as before at 60 fps and half as many at 240.
- The shown place is written into every object that moves, once a frame, and taken back once.

`tick_rate` can be 30 to 240. Everybody in a match should have the same; nothing checks that.

## Tested

`tests/enhanced/test_ticks.py`, in the emulator:

- Ticks at 24 to 1,000 fps with frames that vary by 20%: as many as the time asks for, each exactly 1/120 s; stalls, pause, slow
  motion, catching up, and `tick_rate=0`.
- 600 key and mouse events, seen by ticks at any time: each knows just what had happened by its end.
- The game's own scene (`InitializeGraphicsDatabase`, all 95 kinds, the original's hand-over): a model, a skeleton and a camera in frames of any
  length are where they were a tick ago, within 2 mm; the game reads its own values; what stops, jumps, is destroyed or new.
- The view against the mouse, at up to 2,400 degrees a second: within 0.001 degrees.
- The steps of the loop and their order.
- Dissolving, trees in view and the time for motion blur at 3 to 500 fps, with ticks and without.

In the real game, two copies under Wine on one slow machine (a few frames a second, 12 ticks each), both with ticks:

- A match of two rounds from the lobby to the result, with the change of sides; menus and loading. Nothing crashed.
- Co-op in the campaign: both in one world, where each game has the other's player within 0.2 m while moving and 0.02 m at rest.
- The step of a dissolve is 0.125 a frame, which is 0.1 s of 0.8 s.

**Not tested:** Windows, a real graphics card, high frame rates in the real game, a real pad, a mission or a match with more than two.
