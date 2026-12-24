# The first-person camera

How the player's view gets from the input to the matrices the renderer draws with, in the PC prototype. Addresses are
that build's; member offsets are PC offsets.

## Order within a frame

`CXGame::Update` (`181481080`) runs, in this order:

1. `UpdatePrePhys_Step1` (`180859260`): terminals. `CViewportCache::Update` (`1808385B0`) converts the camera of the
   frame before for the HUD and other users on the CPU.
2. `UpdatePrePhys_Entity` (`18083CBF0`): pawns. Look input, look angles, animation parameters.
3. Physics.
4. `UpdatePostPhys_Entity` (`18083CE00`): the camera component. It asks for updates after the physics only
   (`18067B430`).
5. Rendering, from a copy of the scene camera.

## From input to view

1. `CPawnInputListener::ProcessLook` (`180C3A230`) applies inversion, sensitivity and the multipliers for aiming,
   sprinting and cover, and leaves two numbers: `m_lookUpDown` (+0x104) and `m_lookLeftRight` (+0x108).
2. `UpdateLook` (`180C53690`) turns them into angles. Mouse: the value times 180 degrees, without the frame time. Stick:
   a speed, times the frame time. Looking down first uses up what recoil has raised. The result, wrapped to ±pi, is the
   desired look and aim angles (`CPawnDataContainer` +0x8C and +0x98).
3. `CPawnBeautifierFirst::Update` (`180B39A30`, `ComputeLookAngles` `180B27630`) adds the yaw of a vehicle, looking down
   while falling, the sway and the snap to targets (`180B1E430`), clamps pitch and yaw, and writes the effective angles.
4. The angles go to the body, not to the camera. Pitch is a parameter of the animation tree (`UpdatePlayerMoveState`
   `180B2F5A0`), yaw the orientation of the pawn's entity (`CPawn::UpdateMovement` `180C208D0`).
5. `CCameraPawnComponent::Update` (`180871E30`) reads the result back from the skeleton:
   - position: the camera's entity, which is bound to the camera bone, plus `m_positionFractions`;
   - rotation: `CPawnBody::GetBodyPartRot(BONE_CAMERA)` (`180BD0FF0`), blended with what a script has it look at
     (`180865A50`), times the sum of all offsets (`m_cameraOffset`, from `180871670`: the pawn's own, shakes, cinematic
     shake, sway, recoil, beautifier). The offsets' position is rotated and added;
   - then the blend from the previous camera (`180681C00`), and the field of view (below).

   `CSimpleCamera::SetAngles` (`1801268F0`) stores angles and front, up and right vectors in the scene camera.
   `CCameraComponent::Update` (`18067B500`) finishes field of view and clip distances.
6. The scene camera exists twice. The game changes the original (`ModifyOriginal` `1801E83D0`); `PrepareUpdate`
   (`1801E8670`) makes it the copy that the renderer reads.
7. `UpdateViewportPrivateData` (`18029A720`) goes through `InitializeControlCameraV2` (`180292130`) and
   `ConvertSceneToControlCamera` (`18023D8D0`) to `CControlCamera::Update` (`18016A5D0`), which builds every matrix, the
   vectors and the culling frustum (`1801699C0`). The viewport keeps three cameras:

   | Offset | Camera |
   |---|---|
   | +0x20 | culling; its far plane may be nearer (`18023DA10`) |
   | +0x440 | rendering, with inverted depth |
   | +0x860 | the previous frame's, for motion vectors and reprojection |

8. `SetCameraParameters` (`180296530`) and `SetPreviousCamera` (`180283C00`) fill the shader constants.
   `FrameViewCloneViewportProviderForNearZ` (`18029A980`) makes a second set for weapon and hands, with the near field
   of view. `ComputeCamVectorScalesAndOffset` (`180235580`) and `SetupViewportFog` (`18032C730`, `1802FEE70`) derive
   more from the camera.

## Delay, smoothing and the frame rate

| Where | What | Depends on the frame rate |
|---|---|---|
| Steps 2 to 5 | The view waits for animation and physics of its frame. | no |
| Step 6 | The renderer works on the copy, up to a frame behind the game. | a frame's length |
| `CViewportCache::Update` | Users on the CPU see the camera of the frame before. | a frame's length |
| `UpdateLook`, stick | While the stick moves outwards, its value is averaged with last frame's (+0xAC, +0xB0). | yes |
| `UpdateLook`, mouse | Neither smoothed nor scaled by time. | no |
| `UpdateCameraOffsetModifiers` `18086B6E0` | Beautifier offset: `x = (0.3 x + dt target) / (0.3 + dt)`. | yes |
| `UpdateCameraOffset` `180871670` | An offset the pawn lets go of fades out linearly over a set time. | no |
| `UpdateLookAt` `180865890` | Weights move linearly for one second. | no |
| `BlendWithPreviousCamera` `180681C00` | From a fixed snapshot of the old camera, over `fCameraBlendTime`. The time is reduced after use: the first frame shows the old camera only. | that one frame |
| `EnableFOVOverride` `180673110` | Linear, or a smooth step to a power, over a set time. | no |
| Noise in `UpdateCurrentFOV` `180861DC0` | At most 0.15 radians a second towards the noise, then on it. | no, but see below |
| `UpdateCameraMovement` `18086BBA0` | Shake: of up to three playing, the strongest on each axis; nothing smooths the change from one to another. | no |

## Field of view

Radians, horizontal, and meant for a 16:9 picture. There are three: current (the world), near (weapon and hands) and
typical (without zoom).

1. The camera component's own: 75 degrees, near 65, unless the entity's data say otherwise. The pawn's skills can
   replace the near one.
2. `UpdateCurrentFOV` moves it towards the pawn's base, zoom and second zoom values, one after another, each by its
   magnitude of 0 to 1. Cinematic shake and noise are added. A debug value above 0 replaces everything so far.
3. `CCameraComponent::Update` multiplies current and near by `CRenderConfig::m_fovScaleFactor` (+0x54), zoom included,
   and then blends to the override that a script may have set. The typical one isn't scaled.
4. `GetAspectAdjustedFOVFromWidescreenFOV` (`18022B000`): with `m_forceWidescreenFOV` the value becomes
   `2 atan(tan(fov / 2) * aspect * 9 / 16)`, so that the vertical field of view stays that of 16:9. Without it, the
   horizontal one stays and a wider picture loses height.
5. `CControlCamera::Update` divides the tangent by the aspect ratio for the vertical one.

**Nothing clamps it.** The Xbox 360 Release build asserts 0 to pi at each step of `UpdateCurrentFOV`; the PC build has
no check. A field of view option has to keep the final value sane itself. The override of step 3 comes after the scale,
so scripted views ignore the option. What the enhanced build does about all this is in [fov.md](fov.md).

## What a late latch has to update

Built, see [late-latch.md](late-latch.md): it turns the direction where step 7 takes it from the scene camera, so that all
of the following is made from the turned view, and nothing has to be updated afterwards. This list is for a latch that comes
later than that.

The angles can't be written into the pawn's data late: the view is an animated bone's rotation, already evaluated. What
can be applied late is the difference that new input makes. Yaw turns the view about the world's z axis, pitch about the
camera bone's x axis, which is the camera's own while no offset (sway, recoil, shake) is on it. The position and the offsets
stay as simulated. New input has to go through the same inversion, sensitivity and limits as steps 1 to 3, and the simulation
must still get it in its next frame, once. Leave it out where the view isn't the player's: during a blend, a look-at, a
locked position, or cinematics.

The difference has to be applied to, in `CControlCamera` (rendering camera at +0x440):

| Offset | Value | Changes with rotation |
|---|---|---|
| 0x30, 0x70 | view, its inverse | yes |
| 0xB0 | view with z up (`m_viewMatrixPure`) | yes |
| 0xF0, 0x130 | projection, its inverse | no |
| 0x170, 0x1B0 | view-projection, its inverse | yes |
| 0x1F0 | position | no |
| 0x1FC, 0x208, 0x214 | front, up, left | yes |
| 0x230 | culling frustum | yes |
| 0x400, 0x40C | user direction and up, the input to `Update` | yes |

The simplest way is `SetDirection` (`1801665C0`), `SetUp` (`180166650`) and `Update(true)` on the camera. `Update`
doesn't straighten up against direction, so rotate both by the same rotation.

Constants that `SetCameraParameters` derives, by offset in the provider:

| Offset | Value |
|---|---|
| 0x30 | `m_viewProjectionMatrix`, jittered |
| 0x120, 0x170 | `m_viewMatrix`, `m_invViewMatrix` |
| 0x1C0 | `m_viewRotProjectionMatrix`, jittered: view without its translation, then projection |
| 0x2E0, 0x300, 0x320 | `m_cameraRight`, `m_cameraDirection_FOVDeg`, `m_cameraUp` |
| 0x680 | view-projection of the culling camera |

A pure rotation leaves the others alone: 0x80 and 0xD0 (projection, its inverse), 0x260 to 0x2C0 (view point, positions,
fractions), 0x340 to 0x380 (clip distances, depth, size of the near plane).

Also:

- **The weapon's pass** has its own set of constants. Weapon and hands stand where the simulation put them for its own
  view, so this set must keep that view, now and as the previous one. With the turned view they would trail behind on the
  screen.
- **The previous camera.** Next frame's (+0x860, constants `m_viewRotProjectionMatrix_Previous` at 0x210
  and the previous position at 0x2A0) must be the one that was drawn, not the
  simulated one, or motion vectors and temporal filters are wrong.
- **Culling** ran with the old camera (+0x20). Either widen its frustum by the largest rotation the latch may add, or
  accept missing objects at the edges.
- **Whatever was computed from the old view** before the latch: deferred lighting's view vectors (`180235580`) and
  anything put into view space on the CPU. Latch before these are filled, or refill them. Fog isn't concerned: it uses the camera's height and clip distances.
- **The HUD** uses the camera of the frame before and lags by one more latch.

## Defects

`CCameraComponent::Update` scales in place, so a camera that doesn't set its field of view each frame has it scaled
again each frame. The pawn camera sets it. `UpdateCurrentFOV` runs a second time for the near value and moves the noise
a second time, so with both on, the noise runs at double speed and differs between weapon and world.
`UpdateViewportPrivateData` keeps the time of its last run in one static (`182CDF7F0`) for all viewports. The complete
list is in `records/bugs.tsv`.

## Reconstructed

`code/core/math`, `code/graphicstoolbox/camera.cpp`, `controlcamera.cpp` and `camera/simplecamera.cpp`,
`cameracomponent.cpp`, `code/game/camera/camerapawncomponent.cpp` and `cameragamecomponent.cpp`, all without
constructors and property registration where these belong to components, and parts of `projectionmatrix.cpp`,
`camerahelper.cpp` and `camerashakeandrumblecomponent.cpp`. Of steps 7 and 8:
`code/graphicsrenderer/renderer/framerenderer/highlevelviewinfo.cpp` (our name), `viewportshaderparameterprovider.inl`, the
second half of the fog (`scenerendererframegraph.cpp`), and the way to the GPU (`shaderparameterprovider.cpp`, our name). Steps
1 to 4 and 6, and `CHighLevelViewInfo::Initialize`, were read, not reconstructed: their addresses and offsets come from the
disassembly.
