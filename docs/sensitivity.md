# Sensitivity in the enhanced build

One mouse count turns the view by `sensitivity * 0.0066` degrees, right, left, up and down alike. Down the sights it is
that times `ads_sensitivity`. Nothing else changes it. Both are in `fc4_enhanced.ini`; the unit is Modern Warfare 2019's.

    counts for a full turn = 360 / (sensitivity * 0.0066)
    cm for a full turn     = counts / DPI * 2.54

| Sensitivity | Counts | cm at 800 DPI | at 1600 | at 3200 |
|---|---|---|---|---|
| 0.75 | 72,727 | 230.9 | 115.5 | 57.7 |
| 1.5 (default) | 36,364 | 115.5 | 57.7 | 28.9 |
| 3 | 18,182 | 57.7 | 28.9 | 14.4 |
| 6 | 9,091 | 28.9 | 14.4 | 7.2 |

`ads_sensitivity` 1 keeps the same cm for a full turn at every zoom. Another value comes in gradually with the weapon's
own way into its sights, and applies in full once it is there. Binoculars count as sights.

## What no longer counts

Frame rate, counts per frame, field of view, zoom, weapon, hip fire, stance, sprint, cover, `m_aimSpeedModifier` of the
body, slow motion, intuition, and in the options menu:

- **The sensitivity slider is ignored for turning.** Its 101 steps can't hold 1 exactly and lose a step when read back
  (B0027), and an old profile would quietly change the distance for a full turn. It still scales what the original code
  passes to animation and sway.
- **Acceleration is ignored**, even if the profile has it on (B0014).
- **Invert Y works** as before.

The gamepad takes the original's path, with its curves, acceleration and aiming help.

## How it works

1. `CInputController::Update` (P0006) sends every movement, without curve or power. An action carries the raw counts next
   to its value, and nothing on the way changes them.
2. `CPawnInputListener::ProcessLook` (P0010) lets the original do its work for animation, sway and sprinting. It then takes the raw counts,
   makes them degrees and adds them to two doubles.
3. `CPawnInputListener::UpdateLook` (P0010) adds them to the angles once, in double precision, writes the angles as floats and
   keeps what rounding left for the next turn.

A count is used exactly once. It waits if a frame has no game time. It is dropped while the game is paused, while an item
or crafting wheel is open, while a script locks the view, on a reset of the inputs, and while the pawn uses a mounted weapon, which
has its own path. `GetMouseDegreesPerCount` (`enhanced/input/sensitivity.h`) is the one place with the unit: a late latch
must use it too.

## Game effects that stay

| Effect | Where | What happens to the hand's turn |
|---|---|---|
| Recoil | `UpdateLook` | Pulling down takes back the recoil first; both together are the exact turn |
| Pitch and yaw limits | `ComputeLookAngles` 180B27630 | The view stops there and turns back at once: nothing piles up |
| Sway, shakes | the same | Added on top, and taken out again the next frame |
| Vehicle turning under the player | the same | Added on top |
| Looking down in a long fall | the same | Only after some time without look input |
| Melee | `SnapAtTarget` 180B12880, from `CMeleeAttack::TryMeleeSnapAtTarget` | For the length of the blend the view goes to the target, over the player's input |
| Blocked directions, locked look | `m_blockLook*`, `m_lookLocked` | Counts that way are dropped |

## Auto-aim

None turns the view for the mouse.

- `ApplyIronSightHelper` and `ApplyShootCorrectionHelper` run for the stick only (`ApplyAimingHelpers` 180C54C00).
- `FollowEnemy` 180C4FEA0 is switched on for the stick only, but the original kept following after a change from stick to mouse.
  P0010 switches it off.
- Focus fire (flick to a target) also takes the mouse, but it needs `m_isInMarksmanMode`, and in the game's code only the
  constructor was found to write it, with 0. If it were set, the mouse would still turn the view exactly.
- Shooting while driving may lock on to a target (menu option). It moves the weapon's reticle, not the view.

## Everything else the mouse moves

| Listener | Signal | Original | Now |
|---|---|---|---|
| `CPawnInputListener` 180C568D0: on foot, swimming, vehicles, animals | `look` | see above | exact |
| `CMountedWeaponInputListener` 180CE9F70, 180CFBB80 | `look_mw` | counts times frame time: 17 times slower at 1,000 fps than at 60 | exact (P0011); the spread from turning is as before |
| `CCameraThirdInputListener` 180872D50 | `look`, `killcam_look` | times frame time, nearly nothing | exact (P0012), without `ads_sensitivity`; Y isn't inverted, as before |
| `CSpectatorInputListener` 180DE1380 (multiplayer) | `killcam_look` and one whose name isn't known | times frame time | exact (P0116), without `ads_sensitivity` |
| `CVehicleInputListener` 180C97040, a vehicle's own view | `mouse_look`, which the shipped map doesn't send | times frame time | exact (P0115) |
| `CPawnInputListener::UpdateCameraOffset` 180C39DB0, while a script holds the pawn | `look` | times frame time | exact (P0116) |
| `CCameraThirdVehicle`, `Orbital`, `Free`, `Spectator`, `Overview`, `SW` listeners, map editor | `camera_look` | times frame time where read (vehicle camera) | unchanged: priority `Cinema` |
| `CMortarInputListener` 180D1DC80 | `look` | moves a point on the ground, times frame time | unchanged; it isn't a view that turns |
| `CWorldMapInputListener` 181314210 | `mouse_map_move` | drags the map | unchanged |
| `CFCXFireMainHudUI` 1812084C0 | `UpdateRightStick` | picks a wheel's slot | unchanged |
| Menus | | the Windows cursor | unchanged |

**In vehicles** the shipped map sends `look`, as on foot, to `CPawnInputListener`, so P0010 already made that view exact.
`CPawnBeautifierRidableEntity::ComputeLookAngles` 180B5A810 takes the pawn's wanted angles less those of the vehicle one frame
before, and adds the vehicle's turn; for the player's own pawn nothing on that way smooths them. `mouse_look` would come on
top, in `ComputeCamLookAngles` 180B56980. Gliders, the gyrocopter and elephants have no mouse look of their own.

`look` of a stick: a value from an earlier frame no longer turns the view while the look is locked or no action comes (B0179,
in P0010's `UpdateLook`).

## Tested

In play, from the hip and in the sights of one weapon ([enhanced build](enhanced-build.md#checked)). The rest is
`tests/enhanced/test_aim.py`, in the emulator only. The original's code and ours run together frame by frame, from
the controls to the pawn's effective angles. HID, services, animation and physics around them are stand-ins.

36,364 counts at sensitivity 1.5 are 360.0036 degrees. Fed with frame times from 0.4 to 50 ms at random:

| Counts a frame | Frames | From the hip, off by | Down the sights |
|---|---|---|---|
| 1 | 36,364 | 0.0000005 degrees | 0.0000005 |
| 7 | 5,195 | 0.0000005 | |
| 100 | 364 | 0.0000005 | |
| 1,000 | 37 | 0.0000005 | |
| 1 to 4,000 at random | about 60 | 0.0000005 | 0.0000021 with `ads_sensitivity` 0.5, half a turn |

The original, with a curve like the shipped one and menu sensitivity 0.85, turns by 8, 9 and 69 degrees for the same counts at 1, 10 and
100 a frame. CI runs a tenth of a turn at 1 and 7 counts; `FC4_FULL_TURN=1` runs all of it. Sway leaves the view off by its own
momentary amount, never more. Mounted weapons are within 0.0005 degrees in 10.

`tests/enhanced/test_look_elsewhere.py` does the same for P0115 and P0116, in the emulator only.

Not tested: that the camera shows the effective pitch exactly. Yaw is the entity's orientation, but pitch goes through the
animation tree ([camera.md](camera.md), step 4), and that part was only read.
