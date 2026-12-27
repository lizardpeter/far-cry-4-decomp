# Weapons: from the trigger to the hit

Addresses are of `pc_proto`. Everything measured here was measured in the emulator, on the original's code with stand-ins
around it. In play only P0161 was
looked at: in a match under Wine, with frames of 40 ms, a rifle of 600 rounds a minute shot after 2 and 3 frames in turn.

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
   state. But that one is paused until its animation has started, later in the frame, so the rest is lost (B0260, P0161). `stopshooting` counts at the end of the cycle.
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
| Full auto, 600 rpm, held 2.5 s | 600 | 600 | 576 | 600 | 588 | P0161 |
| with P0161 | 600 | 600 | 600 | 600 | 600 | |
| Full auto, 857 rpm, held 2.5 s | 600 | 720 | 785 | 847 | 833 | P0161 |
| with P0161 | 851 | 851 | 857 | 856 | 856 | |
| Semi-automatic, 380 rpm, each press before the weapon is ready | 300 | 327 | 360 | 369 | 375 | P0103 |
| with P0103 | 378 | 380 | 380 | 380 | 380 | |
| 9 clicks a second with it, shots in 3 s | 14 | 14 | 14 | 18 | 19 | P0103 |
| with P0103 | 19 | 19 | 19 | 19 | 19 | |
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
- **First shot**: in the frame that sees the press at any frame rate. A press and release between two frames is P0020's.
- **P0100.** The original lets the spread go back from the frame after its peak: 33 ms after a shot at 30 fps, 10 ms at 500.
  The enhanced build waits for 33 ms at any rate. At 30 fps it calls the original. This makes long bursts at a high frame
  rate stray more than in the original on PC, and as on the consoles. 144 isn't a multiple of 30, so a shot there can come
  a few ms early or late, which is the 0.03 degrees left.
- **P0161.** Every state with an animation is paused from `CGOStateAnim::Activate` 180A76C10 until the animation has started
  (`OnMoveStateStart` 180A72380). FireBullets is such a state and is entered anew for each shot, so in the original a shot lasts whole
  frames: a weapon of 857 rounds a minute fires 600 at 30 fps and 720 at 60. The enhanced build doesn't pause it, for the
  player's weapons and the AI's alike. In the consoles' 30 fps
  a fast weapon was as slow as that, so on PC such weapons, and enemies who have them, are now a little faster than anyone has played them.
- **P0163.** Other states with an animation, such as those of a reload, still wait for it, but the time of the frame that they
  began in is given back when they go on. A wait of more than one update is for something else and stays.
- **P0160.** The shots of a burst come at the weapon's intervals from the press, each in the frame that its time falls in, and those
  due before the release all come (B0258). See below.
- **P0101.** The repair tool's timers keep what a frame ran over.
- **Semi-automatic** is P0103, below.
- **Roll**: over within 30 ms, so the consoles never showed it. It doesn't move the aim.

## Where a shot goes: P0102

`SPawnImpl::Update` stores the camera's bone (`CPawnBody` +0x1B0, +0x1C0) before the state machine runs. The frame's look has
been read by then but not animated, so `SetupShot1st` shoots along the view of the last frame: up to a frame behind the
press, and always a frame behind for the later shots of a burst. Arrows, grenades and rockets
(`CWeaponFireProjectileStrategy::FindShootPosAndDir1st` 180D61110) do the same.

Degrees off, mean and largest, while the mouse turns at 500 degrees a second with 1000 reports a second. 24 presses at any
time between two frames, against the view at the press; 48 later shots, against the view of their frame:

| fps | First shot | | Later shots | | with P0102, all |
| --- | --- | --- | --- | --- | --- |
| 60 | 3.84 | 7.55 | 8.05 | 8.84 | under 0.001 |
| 144 | 2.16 | 3.67 | 3.62 | 3.66 | under 0.001 |
| 240 | 1.19 | 2.09 | 2.09 | 2.59 | under 0.001 |
| 500 | 0.74 | 1.05 | 1.05 | 1.05 | under 0.001 |

How it works:

- `UpdateLook` notes what this frame's look turns the view by. The finished shot is turned by that as a whole: aim, sway,
  recoil, sights and spread stay what they were to each other. It still starts at the eye, a projectile at the muzzle turned
  about the eye. The hit, the tracer and what is sent to other players come from that direction.
- If the trigger went down in this frame, the turn stops where the mouse was at that report. Each raw input event has the
  mouse's totals for this (`RawInput::Event`). Inversion, blocked sides, recoil that a turn down takes back and the limits of
  the pitch count as in the look itself.
- Which key or button shoots isn't asked of the bindings. It is learned from presses that came alone, and is the primary button
  until then. It only matters if another key goes down in the same frame; then the first shot after changing the binding can be
  off by the movement within that frame.
- A stick gets this frame's look. Later shots of a press get the view of their frame.

Left as in the original: mounted weapons; places where the yaw is limited (seats, ladders, scripts); the position, which is that
of the last picture.

## A press before the weapon is ready: P0103

In the original the press is lost if it is over before the last shot's state is, and otherwise costs a frame: Idle hears
`startshooting` only in the frame after. The next shot is then timed from that late frame.

- `SWeaponImpl::UpdateTrigger` keeps the trigger down for the game until the shot has come, for a second at most. One press is
  kept, not more. Only single and prepared modes.
- `CGOStateMachineTrack::Update` tells the state after the last shot's of the trigger at once, not a frame later.
- `UpdateBusyTime` and `GetDuration` 180A8CB80 time the next shot from when the weapon was ready. So a shot comes with the
  first frame after its time, and the rate is the designers' on average, never more. As in the original's own rule, the state
  lets go at 99% of its time; the next shot makes up for that.

Automatic fire isn't touched by this. A shotgun or rifle that is worked by hand between shots was only tested as far as the
trigger: how long the press waits.

## From the press to the release: P0160

The original learns of the trigger once a frame. It times a burst from the frame that sees the press, and stops with the frame
that sees the release, leaving out a shot that was due earlier in that frame. So how many shots a press gives depends on where the
frames fall. Of 40 presses of 4 to 450 ms with an automatic weapon at 600 rounds a minute, this many give another number of
shots than the time held asks for (one, and one more for each full 100 ms):

| fps | 30 | 60 | 144 |
| --- | --- | --- | --- |
| Original | 5 | 3 | 4 |
| P0160 | 0 | 0 | 0 |

`CGOStateMachineDriver::Update` 1800B5CB0 runs the player's states up to the moment of the press or release, then the rest of the
frame. `SWeaponImpl::UpdateTrigger` holds the trigger until then. In a frame longer than 1/30 s it runs them in shorter pieces,
since a state follows itself only once in an update: the original gives one shot a frame however long it is.

Only the player's automatic weapons; keys, mouse buttons and, by P0164 ([input.md](input.md)), a pad's trigger. The shots of one frame go where that
frame's view does. Other weapons shoot once a press, so P0103 is all they need.
