# Frame rate

What the enhanced build does so that the game runs at any frame rate, exactly timed, and plays the same at each. The
order of a frame and its threads are in [frame-loop.md](frame-loop.md). The numbers here are from the emulator: the
replaced functions run on made-up clocks, timers and objects. With the fixed tick ([fixed-tick.md](fixed-tick.md)), "frame" below means a tick
wherever the game is updated. The game runs with all of it ([boot.md](boot.md)), but
nothing has been measured there.

## Clock (P0030)

`CTimer::Update` (1800E4370) reads the 64-bit performance counter and works in double seconds. After 1,000 hours the
frame time is still right to a microsecond; the original was off by more than 0.2 ms after 4 hours. The game has no other
clock of its own: `GetTickCount` is used for the play time shown, directory changes and the network library, `timeGetTime`
only by the DualShock 4 library. Two limits stay as they were:

- A frame counts for 0.1 s at most, so under 10 fps the game slows down. Physics and AI rely on it.
- Moments of game time (`CTimeAbsolute`, `CLifeTimer`) are floats: 1 ms steps after 2.3 hours, 2 ms after 4.6. They are
  members of hundreds of classes and are saved, so they can't be widened in place (B0007).

## Pacer (P0031)

`enhanced/framepacing/framepacer.cpp`. There is one wait, at the start of `CTimer::Update`. The clock is read right after
it and the input right after that, so a wait costs no latency, and the frame time is the cadence itself. Work that needs
no input (streaming, save games, online services) is done before the wait.

- **Limit.** `max_fps`, and `max_fps_unfocused` while another window has the focus (30 by default). Frame n is due at
  n / limit seconds; the ticks that don't divide are carried on, so there is no drift. A frame more than a quarter of an
  interval late starts a new cadence, so the next ones aren't squeezed together.
- **Waiting.** A high-resolution waitable timer (Windows 10 1803; an ordinary one before that), then a spin on the counter.
  The timer is asked to wake earlier by a little more than it was late lately: about 0.6 ms with the first kind, up to
  17 ms with the second. The system's timer resolution isn't changed.
- **Without a limit**, or under it, the engine thread can still be faster than the render thread or the GPU. Then it used
  to read the input, finish early and wait. Now it starts later by the shortest wait of the last 16 frames, less 0.5 ms and
  5% of a frame. It replaces the original's sleep in `SynchMainToTargetNextGpuFrame` (1803C4D00). If Reflex sleeps at the
  same place, what is left to wait for goes to 0 by itself.

- **Loading.** `CWorld::Update`, just before `CTimer::Update`, starts the clock of the frame's budget for loading
  (`CBudgetTimer`, 1.5 to 15 ms), and `CRequestManager::Update`, just after it, streams nothing once that has run out. So
  the wait is left out of the budget. Counted in, it used the budget up in every frame, and the main menu never appeared.

There is no other limit in the game: the loading screen's thread draws once a flip, and the menu runs in the same loop.

## What depended on the frame rate

"Tested" means one second, or less where noted, at 30, 60, 144, 480 and 1000 fps gives the same result, and the original
doesn't. Tests: `tests/enhanced/test_frame_clock.py`, `test_frame_physics.py`, `test_frame_rate.py`, `test_core.py`,
`test_input.py`, `test_moments.py`, `test_shots.py`, `test_body_motion.py` (30 to 400 fps).

| What | Address | Fixed | Tested |
|---|---|---|---|
| Frame time rounded to float, sleep while the clock stands still | 1800E4370 | P0030 | 0 to 1,000 hours of uptime |
| Pacing by whole milliseconds and the system tick | 1803C4D00 | P0031 | cadence at 30 to 1000 fps; latency and frame rate of a simulated pipeline |
| Physics steps from a fixed series with a changing rest | 1804A2710 | P0032 | yes, steady and with frame times that vary by 8% |
| Delay of the player's vehicle | 1804A5810 | P0032 | with the original's interpolation (1808E1F60) |
| `DeltaInterpolateTo` | 18001D1D0 | P0001 | yes |
| `BeautifierMaths::DampIIR`: riding, sway, helicopter, grapple | 180868A20, 180907220 | P0033 | yes, 0.2 s |
| Ground angles of animals | 1808AAAD0 | P0033 | yes, 0.2 s |
| Camera's beautifier offset | 18086B6E0 | P0033 | yes, 0.5 s |
| Turning speed of a pawn's animation, first person too | 180B25B90 | P0034 | yes, 0.2 s |
| Removal of soldiers and animals over budget | 1815B9AA0 | P0034 | yes |
| Velocity a ragdoll starts with | 180662000 | P0034 | yes, 0.2 s, on the path without a ragdoll driver |
| Rays and muffling for sounds behind walls | 1804B9450 | P0034 | yes |
| Stick averaged with the last frame's | 180C53690 | P0010 | yes: a push and release turns the same angle |
| First update of an AI's targets | 181745A80 | P0036 | yes |
| Mouse curve over counts per frame | 18079E6D0 | P0006 | yes |
| Camera shake, offsets fading out, look-at, FOV noise | 180874E60, 180871670, 180865890, 180861DC0 | not needed | read: linear in time, or a curve over time |
| AI's regeneration, recoil of the arms | 180EA5940, 180D1B740 | not needed | read: linear in time. The player's own regeneration (`CFCXCountersComponentPlayer`) hasn't been read |
| `CriticalDamp`, `SmoothCD`, `AngleCriticalDamp` | 1814B6BB0, 18087F920, 180B24BD0 | not needed | read: their polynomial is within 0.1% of the exponential while a frame is shorter than the time constant |
| Mouse acceleration, a power of the counts per frame | 18079E6D0 | P0006: gone | |
| A key held for 0.4 s or clicked within 0.35 s | 18079E6D0 | no: known to a frame. What B0017 is about, slow motion, is P0006's | |
| Frames longer than 0.1 s | 1800E4370 | no (B0102) | under 10 fps the game runs slower than time |
| Takedown turning; players seen from outside; swimming; elephant; AI driver's hands | 1813D2640, 1813C9E80, 180B4F1E0, 1813C7D70, 180884200, 1817BFA20 | P0165 | yes |
| Straps and tails | 1804ED060 | P0165 | yes, the acceleration they follow |
| How long a woken entity stays awake: 30 updates | 1806FCA20 | P0166 | yes: a second |
| Characters and objects moved to the physics by `min(k dt, 1)` | 180608AF0, 18065F8B0 | no (B0166): at 30 fps up to a sixth faster than at a high rate | |
| Keys of whole frames, speeding up and slowing down | `UpdateSpeed` 180C3E5D0 | P0158 | yes, on the way walked: [input.md](input.md) |
| Steering a jump | 1804240B0 | P0159 | yes; the height was right |
| Jump and sprint from the frame of their key | [input.md](input.md) | P0162 | yes: height and way |
| States with an animation, such as the parts of a reload | `CGOState::Update` 18009AB60 | P0163 | yes: [weapons.md](weapons.md) |
| Rate of fire, the player's and the AI's | `CGOStateMachineTrack::Update` 1800B3860 | P0161 | yes. The remainder of a frame is kept, but not by a state that waits for its animation, as a shot does: [weapons.md](weapons.md) |
| Shots of a press, from the press to the release | [weapons.md](weapons.md) | P0160 | yes |
| Spread of a burst, repair tool | [weapons.md](weapons.md) | P0100, P0101 | |

Where the original moves by a constant share each frame, the enhanced build takes the consoles' 30 fps as the rate that
share was meant for (`enhanced/framepacing/framerate.h`); `CTimer` starts with a frame time of 1/30 s too.

## A jump (P0159)

`CHkPhysCharacterStateInAir::update` 1804240B0 moves the speed 5% (`m_gain`) of the way to the wanted one in each step, and
leaves 75% of the speed of what the character jumped off. The share now belongs to the step's length, so that the way lost to it is
that of 1/60 s steps. A jump of 1 m, begun at 4 m/s straight on and steered to the side, goes this far:

| Steps a second | 60 | 144 | 240 | 400 |
|---|---|---|---|---|
| Height, original and P0159 | 1.00 | 1.00 | 1.00 | 1.00 |
| To the side, original | 2.42 m | 3.08 | 3.22 | 3.25 |
| P0159 | 2.42 | 2.42 | 2.42 | 2.42 |

On the ground the share is 95% a step, which loses less than 1 ms of the way at any rate. That is left.

## Physics: why not a fixed step

This is about a step for the physics alone, and holds with `tick_rate=0`. The fixed tick is one for the whole game, and blends everything
that moves: [fixed-tick.md](fixed-tick.md).

A fixed 1/60 s step with interpolation would give the same solver steps at every frame rate. But only the vehicle the player
drives is interpolated. Characters, the player's own among them, objects and ragdolls are drawn where the last step left
them, so they would move at 60 Hz at any frame rate; interpolating them all would show the player 17 ms late. Small steps
are safe: the original takes them down to 2.2 ms.

So the physics moves on by exactly the frame's time, in n equal steps, with n the fewest that keep a step under 1/60 s plus
a tenth. From 55 fps up that is one step a frame, below it two or more, down to the original's 1/60 s at 30 fps. Frames
under 2.5 ms are gathered until there are 2.5 ms, as in the original. What still differs with the frame rate is what
Havok does per step (how stiff contacts and joints are), as it did before, but no longer from one frame to the next. With no
rest left to hide, the vehicle's interpolation is cut from 16.7 ms to 2.5 ms.
