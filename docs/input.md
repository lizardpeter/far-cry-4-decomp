# Input: from the device to the view angles

How a mouse count turns the view in the PC prototype, what is lost on the way, and how raw input replaces it. Addresses are that
build's. What happens to the angles afterwards is the camera's part: beautifier, animation, camera, renderer.

## The path

Everything runs on the engine thread, once a frame; with the fixed tick once a tick, which sees the input up to its own end
([fixed-tick.md](fixed-tick.md)).

| # | Address | Function | What it does to a mouse count |
|---|---|---|---|
| 1 | 180099FD0 | `CInput::Update` | Called by `CEngineServices::Update` 1800E7040, near the start of the frame, after the clock. Passes on `CTimer`'s time without slow motion |
| 2 | 1800ABDB0 | `HID::InputMapper::Update` | Runs 3, then marks every control as unread. While a listener for rebinding is set (+0x2B8), controls aren't refreshed |
| 3 | 18009DB20 | `HID::InputManager::Update` | Each driver's `Update`: DirectInput, XInput, the PS4 pad |
| 4 | 1800992D0 | `HID::DirectInputDriver::Update` | Each device: `Acquire`, then `Update` 180095180, or a zero state when it can't be acquired |
| 5 | 180095810 | `HID::DirectInputMouse::UpdateDeviceState` | `GetDeviceState(DIMOUSESTATE2)`: the counts since the last call, as integers. Non-exclusive, foreground |
| 6 | 180095A30 | `DirectInputMouse::GetInputValue` | To float, times `m_axisScale` (+0x888), always 1. Exact up to 2^24 counts a frame. The wheel is divided by 120 |
| 7 | 18009E6A0, 180096FA0, 180097B20 | `Controls::Device`, `Input`, `Neg` | The control bound to the axis. Y is negated by the map (`invert="1"`) |
| 8 | 1800A2480 | `InputMapper::GetControlValue` | 0 while a client of higher rank holds the devices, else the value, kept for the frame |
| 9 | 18079E6D0 | `CInputController::Update` | From `CTerminal::Update` 18080AA10. **Drops repeated counts, curve, acceleration, sensitivity of the map** |
| 10 | 180C568D0 | `CPawnInputListener::Execute` | Signal `look`; `m_LookIsMouseInput` (+0xE8) is set from the action |
| 11 | 180C561E0 | `CPawnInputListener::AimAssist` | `GetWeaponLookSensitivity` 180C30A10: multipliers for hip fire and aiming. The stick's acceleration (180C2D6C0) and target helpers are skipped for the mouse. Flicking to a target can take the input to 0 |
| 12 | 180C3A230 | `CPawnInputListener::ProcessLook` | Menu sensitivity (0.2 to 4), inversion, the body's aim speed, sprint and cover multipliers. Kept in `m_lookUpDown` (+0x104), `m_lookLeftRight` (+0x108) |
| 13 | 180C53690 | `CPawnInputListener::UpdateLook` | Times 180 degrees, added to the effective angles, written as the desired ones. Looking down uses up recoil first |
| 14 | 180B27630 | `CPawnBeautifierFirst::ComputeLookAngles` | Limits, sway, snapping to targets; writes the effective angles |

One count is `0.0002 * 180 = 0.036` degrees at curve gain 1, menu sensitivity 1 and no other multiplier. 0.0002 is the
`sensitivity` of the `look` binding in `actionmaps\hidinputmap.xml` (`patch.dat`). Mounted weapons use `look_mw`, 0.0022.

The mouse isn't smoothed and isn't multiplied by the frame time. No code on this path reads the "smoothness" values that
the profile still has.

## What is lost, delayed or altered

By weight. Each is a row in `records/bugs.tsv`.

1. **Repeated counts are dropped** (step 9). `action="updatemouse"` is an `UpdatePair`: when both axes equal the last
   frame's, nothing is sent. The `look` signal also has a stick binding, `updatealways`, which then sends its zero. The
   original's code, run in the emulator with these two bindings:

   | Frame | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
   |---|---|---|---|---|---|---|---|
   | Counts x | 1 | 1 | 1 | 2 | 2 | 1 | 1 |
   | Sent | 0.0002 | 0 | 0 | 0.0004 | 0 | 0.0002 | 0 |

   Slow aiming at a high frame rate is hit hardest.
2. **A curve over the counts of one frame** (step 9), acceleration on or off. Under 40 counts (`g_MouseCurveMultiplayer`
   182C25158) the length of the movement is replaced by `40 * curve(length / 40)`, curve `Weapons:AimCurves/Mouse_Curve`:

   | Counts a frame | 1 | 5 | 10 | 20 | 28 | 35 | 40 and up |
   |---|---|---|---|---|---|---|---|
   | Gain | 0.28 | 0.29 | 0.33 | 0.52 | 0.67 | 0.85 | 1 |

   The same hand movement, 2,000 counts a second, turns the view by 1.0 at 30 fps, 0.80 at 60, 0.38 at 144, 0.31 at 240
   and 0.28 at 500.
3. **Acceleration** (step 9), when on: `length ^ exponent`, 1 to 1.6 from the menu, again of one frame's counts.
4. **One poll a frame** (step 5). Presses shorter than a frame are never seen, and nothing has a time stamp.
5. **Early sampling** (step 1). The poll comes before AI, animation, physics and the camera, and the renderer works a frame
   behind.
6. **Frames without game time** (`UpdateTerminalListener` 180C54AA0): counts are read, but `UpdateLook` isn't called.
7. **A lost device** (step 4) makes the driver release and enumerate all of them, and the rest of the frame's input is
   skipped.
8. Smaller ones: a failed `GetClientRect` repeats old counts (step 5); only the first mouse is bound (18009E8A0); sensitivity
   has 101 steps; angles are float radians, which is fine for one count but not for summing thousands of tiny steps.

The enhanced build takes 1 to 3 and the frames without time away: [sensitivity.md](sensitivity.md).

High DPI alone loses nothing: no step clamps or rounds a mouse value. It only moves the counts up the curve.

## Keyboard and pads

- Keyboard: `GetDeviceState`, 256 keys. An input's index is its USB HID usage, translated by `m_USBKeyToDInputKey`
  1825DAF50. Pressed and released compare this frame with the last (`InputManager::IsButtonPressed` 18009DD60).
- Pads that XInput or the PS4 driver doesn't take come through `DirectInputJoystick`, or `DirectInputGameController` when
  their product is in the table of `CreateJoystickDevice` 18009B890. Axes have a fixed dead zone of 1/6.
- XInput pads are one device, the one used last (`XInputDriver::Update` 1800A5D70). Their sticks' own dead zone is the whole
  range: only what lies past the circle of radius 32767 counts (`GetInputValue` 18009F7B0). The enhanced build has none there
  (P0023), as the Xbox 360 build.
- Sticks, step 9: round then square dead zone, then a curve. Then steps 11 to 13: limited acceleration, sensitivity, a mean
  with the last frame while the stick moves outwards, times the frame time.
- Menus use the Windows cursor (`CInput::GetMenuMouseAxis` 1800984A0), not the counts.

## Raw input in the enhanced build

P0020 to P0022 (pads: P0023). `enhanced/input/raw_input.cpp` is a thread of its own; `DirectInputMouse` and `DirectInputKeyboard` take
their state from it in `Acquire` and `UpdateDeviceState`, and no later step knows. It replaces steps 4 and 5 above. Step 9 is
P0006's; the sensitivity comes after that.

**The thread** (highest priority of its class, asleep between reports) owns a message-only window that `WM_INPUT` comes to.
It takes the message, then everything else that is waiting with `GetRawInputBuffer`, so a burst is one run and the order is
kept. It publishes three things that only grow, for any number of consumers (`enhanced/input/raw_input.h`):

- `GetMotion`: counts of all mice since the start, two 64-bit sums, always from the same moment, with the time of the newest.
  Positions (`MOUSE_MOVE_ABSOLUTE`: tablets, remote desktops, virtual machines) become differences in pixels, per device.
- `GetChanges(code)`: how often each key or button went down or up. Odd is down. `GetWheel`: the wheel's sum.
- `GetEvent`: the last 1,024 changes in order, with their `QueryPerformanceCounter` times and the mouse's totals at each.

**One frame of a consumer** is the difference to what it saw last. So nothing is lost at any polling rate, DPI or frame rate,
nothing is taken twice, and the late latch can read the same counts as the simulation. `GetGameMotion` is what the simulation
has taken: the counts since then are `GetMotion() - GetGameMotion().taken`, to be used only while `isTaking`.

- **Short presses.** `Switch` shows a press and its release for a frame each, whatever happened between two frames; several
  presses within one frame show as one. The wheel gives whole notches, adding up the parts that fine wheels report, and rests
  for a frame between two turns: a binding for a press gets each, and nothing of the sum is lost.
- **Focus.** Input counts only while a window of the game's process is in front. The devices are acquired only while the
  game's own window is, as DirectInput's `DISCL_FOREGROUND` did, and forget then what came before; a key that is held is down.
  A release always counts, and those that Windows hid (lock screen) are caught up with `GetAsyncKeyState`.
- **No fallback.** When Windows refuses the registration, `fc4_enhanced.log` says so and the device does nothing.
- **DirectInput** still lists mouse and keyboard and names their buttons and keys. They are never acquired, so it neither
  hooks nor registers anything for them. Pads stay with it.
- **Menus** keep the Windows cursor; its clipping and `MOUSE_POSITION` are as in the original. Windows' own messages stay on
  (no `RIDEV_NOLEGACY`), for menus and typing. `RIDEV_NOHOTKEYS` stands for DirectInput's `DISCL_NOWINKEY`.
- **Which button is primary** follows Windows' setting, as with DirectInput. Raw input reports the physical ones.
- **Right-hand keys.** Right Ctrl, Shift and Alt, keypad Enter and the key next to left Shift have inputs of their own (HID
  usages E4, E5, E6, 58, 64) and, as in the original, are their twins too. Once a control reads one of them it stops being the
  twin. The shipped action maps have none. The options menu can bind them (P0118): the game's screen
  (`CFCXOptionUI::UpdateNotification` 1814AC980) asks for 94 keys without them, so ours looks first whether one of these was
  pressed. Their names in the profile are the game's (`KB.RCONTROL`), but for `KB.NUMPADENTER`, which the original wouldn't
  know. The menu shows them with the pictures the game has for them; those of the right-hand keys may look like the left ones'.
- **XInput** (P0117): a slot without a pad is looked at once a second, one slot every quarter of a second. The original asks
  all four in every frame, for which Windows searches for a pad each time.
- Tab is hidden while Shift is down only if Steam's overlay is loaded (the original always hides it). F2 is as before.

A device that is lost no longer makes the driver enumerate everything (P0021): it is marked as gone, the others are read on,
and the same object is set up again when Windows reports the device.

**After the thread.** An action carries the raw counts beside its value (P0006), and the view turns by those alone, in any
split over frames; frames without game time keep them for the next (P0010, [sensitivity.md](sensitivity.md)). What
arrives after a frame took its counts turns only its matrices ([late-latch.md](late-latch.md)).

## When a key counts: P0158

A frame simulates the time from the clock's last reading to this one, and the input is read right after the clock. So what is new
to the frame happened within just that time. The original takes the keys that are down at its end for all of it, and moves the pawn
by the speed that it has come to by the end (B0256). How far a tap goes then depends on the frame rate and on where it
falls between two frames. Centimetres walked for a key held 80 ms, at any of 31 times between two frames; 4 m/s, speeding up at
25 m/s² and slowing down at 30, as the campaign's player does:

| fps | 30 | 60 | 144 | 240 |
|---|---|---|---|---|
| Original | 12.2 to 26.1 | 11.3 to 17.2 | 13.9 to 16.4 | 14.7 to 16.2 |
| P0158 | 14.7 | 14.7 | 14.7 | 14.7 |

- **Shares.** `GetShareOfFrame` (`enhanced/input/moments.h`) says which part of the frame's time an event's counter time is.
- **Keys.** `DirectInputKeyboard` keeps this frame's key events. `CInputController` asks the controls of the signal `move` once
  more for the keys as they were after each, so bindings, dead zones and curves count as usual.
- **Speed.** `CPawnInputListener::UpdateSpeed` 180C3E5D0 goes through the frame in pieces, each with its own keys, of 1 ms at most
  while the speed changes. The work is the original's in each. The pawn gets the frame's mean speed, the next frame starts from
  the true one. If a script has taken the movement away, or something else has set the speed, that counts as before.
- **Left at whole frames:** a crouch, a lean, the use of things and menus, which begin with the frame that sees the key;
  swimming, climbing by hand and vehicles beyond what `UpdateSpeed` does for them.

The trigger of an automatic weapon has the same: P0160, [weapons.md](weapons.md).

### Pads and mouse buttons: P0164

`enhanced/input/moments.cpp` puts the frame's changes of all devices in order, and `ShowInputAfter` lets each device answer with
its state after the first n of them. XInput gives no times, so `enhanced/input/pad_thread.cpp` reads the pad in use a thousand times
a second and notes when its state changed; without a pad it sleeps. A stick, a trigger or a movement on a mouse button then count
to about a millisecond, as keys do.

### Jumps and sprints: P0162

- **Sprint.** `UpdateSpeed` goes at the old speed until the key's time and sprints from there; the end of a sprint likewise.
  `UpdateTerminalListener` counts how long a sprint has lasted once a frame, and `UpdateSpeed` ends one that has lasted 0 s and is
  faster than a walk. So when a frame is gone through in pieces, the pieces have to count too: P0158 alone broke off every sprint
  just after it began.
  In a match under Wine the sprint then held at 7.5 m/s over 16 frames in a row until the key came up.
- **Jump.** The physics goes through the whole frame with the jump from its start. `CPawnInputListener::ProcessJump` 180C3A980 notes
  the key's time, `CPawn::UpdateMovement` 180C208D0 and the controller's `SetMoveInput` 1804851C0 hand it on, and Havok's state in
  the air holds the character on the ground until then. The pawn then is on the parabola that began with the key, within 1.5 mm, at
  60, 144 and 240 steps a second. Only for the player's key: vaults, delayed jumps and the AI begin with the frame.

## Tests

**Tested.** Pads, mouse buttons, jumps and sprints in the emulator only (`tests/enhanced/test_pads.py`, `test_moments.py`); no real
pad has been tried.

In the emulator, the thread's own code on made-up `RAWINPUT` runs, and the devices and the driver on top of it
(`tests/enhanced/test_raw_input.py`). `tests/enhanced/native/raw_input_test.cpp` runs the thread on Windows itself: 16,500
movements from `SendInput` at up to 8,000 a second with a second consumer reading, single counts with their latency, 320 keys,
buttons and wheel steps in order, and input without focus. CI runs it (`native` in `enhanced.yml`). Under Wine all counts
and keys arrive; Wine needs its `null` graphics driver for that, because with X11 the moved pointer comes back as movement of
its own. Not tested: a real mouse, several mice at once, and the game in play.
