# The late latch

P0050 to P0053, on by default (`late_latch` in `fc4_enhanced.ini`). The renderer turns the player's view by the mouse
movement that arrived since the simulation read the mouse. Tested in the emulator only, not in the game, and **without
effect until the input is connected** (below). What a view is made of is in [camera.md](camera.md), the threads in
[frame-loop.md](frame-loop.md).

## Where the time goes

| Step | Thread | |
|---|---|---|
| Mouse read, `CInput::Update` 180099FD0 | engine | the counts "taken" |
| Pawns, physics, animation; then the camera, `CCameraPawnComponent::Update` 180871E30 | engine | **P0050** notes the camera, the counts taken and the turn for a count |
| Particles, sound, post effects; wait for the render thread's last frame, 18031D600 | engine | |
| `CSceneObjectManager::Synchronize` 1801C2B00, render thread idle | engine | **P0051** hands the note over |
| `RenderLooped_Threaded` 18030B4C0: wait for the GPU (1803EBC10), command queues, uploads | render | |
| `CHighLevelViewInfo::Initialize` 1802A4C60 → `UpdateViewportPrivateData` 18029A720 → `InitializeControlCameraV2` 180292130 | render | **P0052** reads the counts again and turns the view |
| Culling, `PrepareFrameGraph` 1802B18A0; shadows; the passes; `Present` | render | |

The latch recovers everything between the first line and P0052. Behind it remain the render thread's own work and the GPU.

## Why there

- `InitializeControlCameraV2` is the only place on the render thread that takes a direction from the scene camera. All
  readers of the renderer's copies (182C166B8) were looked at; the others take the position, field of view or water flags.
- Everything later is made from its result: the culling, rendering and previous cameras, both sets of constants, the
  visibility query (`CPrimaryVisibilityPredicate::Setup` in 1802B18A0), shadow cameras, water, light rays (180235580).
  So **culling needs no margin**: it runs after the latch, with the turned camera. The turn isn't bounded either, but for
  the simulation's own limits.
- The previous camera (+0x860) is the last rendering camera (+0x440), so it is the one that was drawn.
- Fog (18032C730, 1802FEE70) uses the camera's height and clip distances only.

The turn is decided once for each frame handed over. A second picture of the same frame, such as a screenshot's, shows the
same view.

## The turn

`front` and `up` are turned about the pawn's pitch axis, then about the world's z. The pitch axis is the camera bone's x
axis: the camera's, with this frame's offsets (`m_cameraOffset`: sway, recoil, shakes) taken off, because the pitch
comes before them. Without offsets it is the camera's own x axis. The position stays: the small arc on which the bone
moves with the pitch comes a frame late.

The scene camera itself isn't written to. While the game leaves a camera alone, the renderer's copy and the game's
original are the same memory, and a turn written there would be counted twice. The simulation takes the same counts in its
next frame as if nothing had happened.

## Weapon and hands

They are placed in the world on the engine thread, for the view before the turn. Drawn through that view (P0053), they are
where they would be on the screen if they had turned with the player. Drawn through the turned one, they would trail
behind by the latch's movement, and sights would leave the middle of the screen while turning. So their constants,
the previous frame's too, come from the simulation's cameras; only the culling matrix is the drawn one. Their place in the
world, for lighting and shadows, is off by the turn.

## When it is off

Not the pawn's camera; a blend from another camera; a script's look-at, also while it blends back; a locked position; not
in first person; a frame in which the camera wasn't updated (pause); `late_latch=0`; and whatever `LatchTurnPerCount`
says no to. Then every byte is the original's.

## Connecting the input

`enhanced/latch/latch_input.cpp` is a stand-in: no counts, no view of the mouse's. The three functions of `latch_input.h`:

| Function | To return |
|---|---|
| `LatchCountsSoFar` | The raw input thread's running totals (`RawInput::GetMotion`). Called on the render thread, so an atomic read of both |
| `LatchCountsTaken` | The same totals at the moment `CInput::Update` took them for this frame, including movement that it dropped (`RawInput::GetGameMotion().taken`) |
| `LatchTurnPerCount` | Radians for a count, with sign: positive yaw is left, positive pitch up, so with normal settings both are negative. With sensitivity (`GetMouseDegreesPerCount`), inversion, aiming and all other factors of `ProcessLook` and `UpdateLook`. How far the view may still turn each way (`ComputeLookAngles` 180B27630). False with menus and wheels, locked look (`m_lookLocked`, `m_blockLook…`), a stick or hat in use, vehicles, mounted weapons, and while the game doesn't take the mouse (`isTaking`) |

Two things to check in the game: that the camera bone pitches by exactly the pawn's pitch (it goes through the animation
tree), and that only weapon and hands are drawn with the second set of constants.

## Tests

`tests/enhanced/test_late_latch.py` runs whole frames through the original `CHighLevelViewInfo::Initialize`, up to 7,000
counts late, 1.1 km from the origin:

- Against the original with cameras whose angles had the counts from the start: the three cameras, the frustum, and all
  constants are equal within 2e-6 of the largest value of each matrix, or 3e-7 of the distance from the origin (0.3 mm).
- Without late counts, and in each case of "When it is off", bit-identical to the original.
- The weapon's constants are bit-identical to the original's for the view before the turn, and give the same place on the
  screen as a weapon that had turned with the player, in this and the last frame.

## A later latch

**The last moment on the CPU.** A constant only marks its provider (+9). The next draw that uses the provider copies all
of it to a buffer, `Map` with discard, in `IShaderParameterProvider::UpdateConstantBuffer` 18014FCA0. So the view could
change until the first draw of `RenderScene3d` 1802B9F70 that uses it, after culling and the recording of shadows. That
would gain their time, but needs:

- the culling camera widened by the largest turn allowed, and the turn limited to it;
- the providers filled again: the frame's (+0xE40), its copy in `RenderScene3d`, the previous matrices;
- what was made from the view until then made again: sky, the light rays, water, the `CSceneRenderContext` copies of the
  cameras (`GenerateDeprecatedRenderContext`).

**On the GPU**, where the buffer is written after submission, just before the GPU reads it. On top of the above:

- One buffer for the view, bound by every pass and never renamed, that the CPU can write while the GPU works: in Direct3D
  11.1 a dynamic constant buffer mapped without overwriting, in Vulkan host-coherent memory. Today each provider gets a new
  buffer from a pool after each change.
- A copy on the GPU at the start of the frame that all passes read, or depth, G-buffer and lighting could see different
  views.
- Every constant that depends on the view computed from that copy in shaders (camera.md lists them), not on the CPU.
- The view that was used read back, or kept on the GPU, for the next frame's motion vectors.
- The weapon's constants left as they are.
