# Field of view

What the setting `fov` of the enhanced build does (P0080 to P0082), and what the original does. Where the values come from
within a frame is in [camera.md](camera.md). Addresses are the PC prototype's. Angles are horizontal, of a 16:9 picture.

## The setting

`fov` in `fc4_enhanced.ini` is Modern Warfare 2019's number: the horizontal field of view of a 16:9 picture, 60 to 120,
default 120. The game's own hip fire is 75. The vertical field of view depends on the setting only; a wider or narrower
picture shows more or less at the sides (Hor+).

| `fov` | vertical | 21:9 (64:27) | 32:9 | 16:10 | 4:3 | weapon and hands |
|---:|---:|---:|---:|---:|---:|---:|
| 60 | 36.0 | 75.2 | 98.2 | 54.9 | 46.8 | 57.9 |
| 75 | 46.7 | 91.3 | 113.8 | 69.3 | 59.8 | 65.0 |
| 90 | 58.7 | 106.3 | 126.9 | 84.0 | 73.7 | 72.1 |
| 120 | 88.5 | 133.2 | 147.8 | 114.6 | 104.8 | 87.5 |

Hor+ is the original's (`GetAspectAdjustedFOVFromWidescreenFOV` 18022B000) while `UseWidescreenFOV` is on, as it is by
default. Two options in the game's video menu change it: widescreen field of view off keeps the horizontal one, and wide
pictures then lose height; letterbox shows 16:9. Both are left to the player.

At 75 the picture is the original's to the last bit, apart from the noise of weapon and hands (below).

## Aiming

`ads_fov_affected=1` is MW2019's "Affected". MW2019 multiplies a zoom, as an angle of a 4:3 picture, by the hip's angle
of a 4:3 picture over 65, its own default hip, and leaves zooms of 30 degrees or less alone. Here the divisor is 59.84,
which is this game's hip of 75 in that unit. With 65, a setting of 75 would have changed the game's zooms. 30 degrees of
a 4:3 picture are 39.3 of a 16:9 one.

| the game's zoom | used by | at 90 | at 120 |
|---:|---|---:|---:|
| 75 | 17 weapons | 90.0 | 120.0 |
| 65 | 7 | 78.4 | 105.8 |
| 50, 51 | 5 | 60.8, 62.0 | 83.4, 85.0 |
| 40 | made by attachments | 48.9 | 67.8 |
| 30, 32 | 3, scopes | 30, 32 | 30, 32 |

The counts are values in the shipped archetype libraries; attachments add -5 to -30 degrees. So the step at 39.3 is
MW2019's own: a zoom of 40 becomes 67.8, one of 39 stays.

- With `ads_fov_affected=0` the zooms are the game's. 17 weapons then go from 120 to 75 where the original doesn't zoom.
- The way in and out is the original's blend, between other ends: no jump, no overshoot.
- The binoculars, which are also the camera, zoom from 75 to 20 without steps, so a step in the rule would be a jump. For
  them the factor fades out from 75 to 39.3.
- A blend that the game starts from the current field of view (`BlendToFOV_DEPRECATED` 180C2CED0,
  `BlendAndRestoreFOV_DEPRECATED` 180C2CF20: takedowns, diving, falling, mounted weapons) starts from what is shown.

## Weapon and hands

They have a field of view of their own, the near one: 65 for a world of 75; 65 to 90 by weapon at the hip, 8.75 to 80
aimed. The original's scale multiplies both alike, which at 120 would make it 104, wider than anything the models were
made for. Here its tangent grows by the square root of the world's: 87.5 at 120. It stops at 90, the widest in the
game's data, or at the weapon's own if that is wider. A scope whose zoom is left alone keeps its near one too, so its
model still fits the picture.

There is no setting for it. Whether the ends of the arms show at 87.5 has to be looked at in the game. On 32:9 more of
the arms shows at the sides, as in the original.

## What follows

| What | How |
|---|---|
| Vehicles, falling, diving (up to 120 in the game's data) | 75 becomes the setting, 120 becomes 130 at a setting of 120, linear between: still wider than the hip, but less so |
| The camera behind a vehicle | the same |
| Cinematics and scripted overrides | shown as authored, Hor+ on wide pictures. The original's scale didn't touch overrides either |
| Cameras of their own (spectators, menus) | as authored; the mortar's starts from the picture before it. The original's scale did change them |
| Culling, ocean, HUD markers | all start from the scene camera or the renderer's, which hold the field of view shown |
| Level of detail | `ComputeZoomFactorV2` (180292750) multiplies distances by sin(current / 2) / sin(typical / 2), so a wide view loses detail in the original. Typical is now the setting, or 75 if that is more: never above 1 at the hip, and no less detail in a scope than before |
| Geometry streaming | goes by distance only (1803BD560) |
| Sun shadows | the cascades are fitted to the typical field of view, so they cover the setting. They ignored that a wide picture shows more: P0081 |
| Signs above tagged targets | sized by the game's field of view: P0082 keeps them the same size on the screen |
| Limits | 1 to 160 degrees before Hor+, whatever was added (B0031) |

`m_currentFOV` and `m_currentNearFOV` of the pawn's camera keep the game's values. Its code reads them, feeds curves with
them and blends from them, and all of that is made for a hip of 75. What is shown goes into the scene camera only.

## The game's own scale

`FOVScaleFactor` in the profile (`CRenderConfig::m_fovScaleFactor`, +0x54) multiplies world, weapon and every zoom. The
prototype's menu has no slider for it: only the configuration file sets it, and two places read it, the camera and the
ocean (180327485, as a lower limit). The enhanced build cancels it in the camera, so an old value does no harm.

## Bugs fixed

- B0030: the noise moved twice a frame and differed between weapon and world.
- B0031: nothing kept the field of view below 180 degrees.
- B0032: the scale was applied in place, each frame again for cameras that set their field of view once. The override is
  applied in place too, and such a camera kept a part of it afterwards.

## Not done

- `FollowEnemy`, the flick to targets and the cone of guided projectiles, all aids to aiming, go on using the game's value.
- `IsPositionInTerminalFrustrum` (181150460) and the test for interesting objects (1811610C0) read the field of view shown
  but not the picture's shape, as in the original.
- A camera's `Activate` sets 75 until its first update. If a frame were drawn between the two, it would show 75.
- Mouse sensitivity doesn't depend on the field of view, here or in the original's path ([input.md](input.md)).

## Tested

At `fov=120` on a 4:3 picture, in play ([enhanced build](enhanced-build.md#checked)). The rest is `tests/enhanced/test_fov.py`, in the emulator: the original's `CCameraPawnComponent::Update` with the two replaced
functions redirected as in the game, then the original's conversion to the renderer's camera, and the tangents in its
projection matrix, for settings, screens and zooms. Nothing here has been seen in the running game.
