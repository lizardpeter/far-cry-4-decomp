# Input: from the device to the view angles

How a mouse count turns the view in the PC prototype, what is lost on the way, and where raw input goes. Addresses are that
build's. What happens to the angles afterwards is the camera's part: beautifier, animation, camera, renderer.

## The path

Everything runs on the engine thread, once a frame.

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

High DPI alone loses nothing: no step clamps or rounds a mouse value. It only moves the counts up the curve.

## Keyboard and pads

- Keyboard: `GetDeviceState`, 256 keys. An input's index is its USB HID usage, translated by `m_USBKeyToDInputKey`
  1825DAF50. Pressed and released compare this frame with the last (`InputManager::IsButtonPressed` 18009DD60).
- Pads that XInput or the PS4 driver doesn't take come through `DirectInputJoystick`, or `DirectInputGameController` when
  their product is in the table of `CreateJoystickDevice` 18009B890. Axes have a fixed dead zone of 1/6.
- Sticks, step 9: round then square dead zone, then a curve. Then steps 11 to 13: limited acceleration, sensitivity, a mean
  with the last frame while the stick moves outwards, times the frame time.
- Menus use the Windows cursor (`CInput::GetMenuMouseAxis` 1800984A0), not the counts.

## Where raw input goes

- **Source.** `WM_INPUT` on a thread of its own, with a message-only window, read in batches (`GetRawInputBuffer`). It adds
  each mouse's counts to 64-bit totals and puts buttons, wheel and keys in a queue with their time. Movement with
  `MOUSE_MOVE_ABSOLUTE` needs converting to differences.
- **Attach** at `DirectInputDevice`, whose methods are all the engine sees. `DirectInputMouse` and `DirectInputKeyboard`
  get their state from `UpdateDeviceState` (vtable +0x98). A raw input mouse takes "total now minus total last taken" there,
  and `GetInputValue` returns it for inputs 8 and 9. No other step needs to know. No fallback to the cursor: when raw input
  can't be registered, say so.
- **Focus.** `Acquire` and `Unacquire` already follow it. Counts gathered without focus are thrown away on `Acquire`.
- **Step 9 has to change too**, or raw input gains little: send `look` every frame whatever the last value was, leave out the
  curve and the power, multiply by the map's sensitivity only. Do it for the mouse's bindings alone. The menu's sensitivity
  should then be a free number, with 1 as 0.036 degrees a count. Without the curve slow movement turns up to 3.6 times
  further than before, so the default needs choosing again.
- **Short presses.** A key that went down and up since the last frame must read as down for one frame, so that
  `IsButtonDown` for this frame and the last still gives a press, then a release.
- **Late latch.** What has arrived since step 5 is taken again just before the frame is recorded, goes through the
  multipliers of steps 11 to 13, and turns only the matrices. The simulation takes the same counts in its next frame, once:
  keep one total for each consumer.
- **Frames without game time.** Take counts only in frames that apply them, or keep them until one does.
