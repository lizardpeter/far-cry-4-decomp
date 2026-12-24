# Weapons: from the trigger to the hit

Addresses are of `pc_proto`. Everything measured here was measured in the emulator, on the original's code with stand-ins
around it. Nothing has been tried in play.

## How a shot comes about

All of steps 1 to 5 happen in the frame that sees the press; the hit follows a frame later.

1. **Trigger.** `CPawnInputListener::ProcessShootingTrigger` 180C2CC60 passes the button's value on every frame to
   `SWeaponImpl::UpdateTrigger` 180D27DA0. Over the threshold (0.15) `NotifyTriggerPressed` 180D11190 signals
   `startshooting` to the pawn's state machine, every frame while it is held. Below it by 0.1, or if the weapon can't go on
   shooting, `NotifyTriggerReleased` 180D19530 signals `stopshooting`. After a shot in a mode other than full auto
   (`UseImpl` sets `m_triggerReleaseRequired`) the trigger has to be let go first.
2. **State machine.** `SPawnImpl::Update` 180C2BB40 runs `CGOStateMachineDriver::Update` 1800B5CB0. The states are data:
   `engine\scripts\engine\objects\pawn\statemachine\weapons.gosm.xml`. In Idle, `startshooting` asks
   `TryStartShooting` 180A98440, which asks `SWeaponImpl::CanShoot` 180D26380 and, through it, whether the last shot's time
   is up (`CEquipmentBase::IsReadyToUse` 180B410C0, half a frame early at most). Then `fire_bullet` starts the state
   FireBullets, out of a sprint after 0.325 s.
3. **Rate of fire.** FireBullets lasts `60 / GetUseRate` seconds (180A8CB80, 180D0E560) and follows itself while the
   trigger is held. `CGOStateMachineTrack::Update` 1800B3860 splits a frame at a state's end and gives the rest to the next
   state, so no time is lost. `stopshooting` counts at the end of the cycle.
4. **Shot.** Each round of the state calls `FireAmmunition` 180A82370, `SWeaponImpl::Shoot` 180D26A00 (sets the recoil,
   `GetRecoilIntensity` 180D266C0, and `m_timeSinceLastShoot` to 0) and `CWeaponFireBulletStrategy::UseImpl` 180D766C0
   (ammunition; the spread to go to).
5. **Direction.** `ShootBullet` 180D6E010, `SetupShot1st` 180D5D480: from the camera, turned at random within the current
   spread (`ApplyRandomAngleSpread` 180D4F180). The ray is cast in the background.
6. **Hit.** `CWeaponFireBulletStrategy::Update` 180D80F10 applies it in the next frame (`ApplyDelayBullet` 180D76D20).

Between shots, each frame: `CWeapon::Update` 180D808B0, `SWeaponImpl::Update` 180D7FAD0, then the strategy's `Update`, which
moves the spread and works out the next shot's (`UpdateBulletSpread` 180D2C510). `CPawnBeautifier::UpdateRecoil` 180B25460
turns the view, `BeautifierMaths::UpdateFOV` 180B15710 moves to the sights.

## Spread

In degrees across: base (by stance, hip or sights, between them by the transition) + shots + movement + turning + jumping -
what the base changed by lately. Attachments and skills multiply. The nth shot of a burst sets the shots' part to
n / `m_maxSpreadBulletNumber` of the way from base to maximum. It grows by 60 degrees a second to there and goes back by 10
(2 for SVD, M133 and Z93). An AK47: base 2.0 and maximum 3.75 from the hip, 0.2 and 1.0 down the sights, 3 shots.

No shipped weapon fires in bursts (`iBurstLength` is 0 in all), and the modifier for turning is 0.

## What depends on the frame rate

| What | 30 | 60 | 144 | 240 | 500 fps | |
| --- | --- | --- | --- | --- | --- | --- |
| Full auto, 600 rpm, held 2 s | 600 | 600 | 599 | 600 | 599 | right |
| Full auto, 857 rpm, held 2 s | 854 | 854 | 855 | 856 | 856 | right |
| Semi-automatic, 380 rpm, each press held until the shot | 300 | 327 | 360 | 369 | 375 | left |
| Pitch of the recoil, AK47, 15 shots | 2.97° | 2.97° | 2.97° | 2.97° | 2.97° | right |
| Largest roll of the recoil | 0° | 0.65° | 1.12° | 1.24° | 1.19° | left |
| Shots' spread at the next shot, AK47, sights | 0.133° | 0° | 0° | 0° | 0° | P0100 |
| with P0100 | 0.133° | 0.133° | 0.161° | 0.133° | 0.133° | |
| from the hip | 1.083° | 0.917° | 0.986° | 0.917° | 0.890° | P0100 |
| with P0100 | 1.083° | 1.083° | 1.111° | 1.083° | 1.083° | |
| Repairs of the repair tool in 4 s | 40 | 35 | 39 | 40 | 40 | P0101 |
| with P0101 | 40 | 40 | 40 | 40 | 40 | |

- **Going to the sights** is linear in time and ends with the first frame past the weapon's time: right. Sway is P0033 and
  P0034 (docs/frame-rate.md).
- **First shot**: in the frame of the press at any frame rate. A press and release between two frames is P0020's.
- **P0100.** The original lets the spread go back from the frame after its peak: 33 ms after a shot at 30 fps, 10 ms at 500.
  The enhanced build waits for 33 ms at any rate. At 30 fps it calls the original. This makes long bursts at a high frame
  rate stray more than in the original on PC, and as on the consoles. 144 isn't a multiple of 30, so a shot there can come
  a few ms early or late, which is the 0.03 degrees left.
- **P0101.** The repair tool's timers keep what a frame ran over.
- **Semi-automatic**: a press is dropped while the last shot's state still runs, so each shot costs a frame. That gets
  better with the frame rate and never beats the weapon's own rate.
- **Roll**: over within 30 ms, so the consoles never showed it. It doesn't move the aim.

## Not fixed: a shot is a frame behind the mouse

`SPawnImpl::Update` stores the camera's bone (`CPawnBody` +0x1B0, +0x1C0) before the state machine runs and before the frame's
look is applied. `SetupShot1st` shoots along that. At 500 degrees a second this is 16.7 degrees at 30 fps, 3.5 at 144
and 1.0 at 500. This was read from the code and not measured. The right fix turns the shot by the mouse counts up to the
click. The raw input events have a time each but not the counts so far, so they would have to carry those.
