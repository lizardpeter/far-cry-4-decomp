# The enhanced build

`enhanced/` becomes one DLL, `XINPUT9_1_0.dll`, that goes in the game's `bin` folder next to the exe. Nothing on disk is
changed, and deleting it restores the original. What it will contain is in [roadmap.md](roadmap.md).

**CPU requirement** — Enhanced requires AVX2 and OS support for saving XMM and YMM state. If the startup check fails, the DLL logs the reason in `Saved/fc4_enhanced.log` and rejects loading before changing any game code. To disable enhancements, set `enabled=0` under `[enhanced]` in `fc4_enhanced.ini`. See [SIMD testing](simd.md).

    python3 tools/fetch_originals.py pc_proto originals --only exe
    python3 tools/build_enhanced.py
    python3 tests/enhanced/run.py

CI does the same and uploads the DLL as an artifact (`.github/workflows/enhanced.yml`). It is made for one build of the
game, currently the prototype. With any other `FC64.dll` it replaces nothing and only forwards XInput.

## How it gets in

`FC64.dll` imports `XINPUT9_1_0.dll`, and Windows looks in the exe's folder first. So its `DllMain` runs once `FC64.dll`
is mapped and relocated, before any of its code. It forwards the four XInput functions to the system's DLL, checks that
this is the right `FC64.dll` (time stamp, size, the first 16 bytes of every function it will replace), and writes a jump
at the start of each. If any check fails, it replaces nothing. The Uplay and Steam ownership checks are patched out
(`P0003`–`P0005`): `VerifyUplayDll` is a no-op, `CSteamClient::IsSteamVersion` is false, and 33 of the 35 `UPLAY_*` import
thunks go to in-process stubs, so no client and no `distribution.steam` is needed and the shipped Uplay loader is never
called.

| File in the game's `Saved` ([saved.md](saved.md)) | |
|---|---|
| `fc4_enhanced.log` | written at every start: what was replaced, or why nothing was |
| `fc4_enhanced.ini` | written at the first start with every setting, its range and its default (`enhanced/runtime/settings.h`). `[enhanced] enabled=0` turns everything off, `[patches] P0001=0` one patch, `[enhanced] count_calls=1` logs how often each replacement ran |

## Mouse input

One count turns the view by `sensitivity * 0.0066` degrees, times `ads_sensitivity` down the sights, and by nothing else
(P0006, P0010 to P0012). The sensitivity and acceleration of the options menu no longer matter. Details, and what else the
mouse moves: [sensitivity.md](sensitivity.md).

P0020 reads mouse and keyboard with raw input on a thread of its own, at any polling rate and without a fallback to the
cursor ([input.md](input.md)). The log says `raw input: mouse` once it is registered.

## Blur

Motion blur (P0097) and depth of field (P0098) are off. `motion_blur=1` leaves the first to the game's own option, `depth_of_field=1`
turns the second on again.

## Paths

The engine's paths are UTF-8. `CNativeFileSystem` handed them to Windows' ANSI functions; P0112 converts them
(`enhanced/files/widepath.h`), so a user name or an installation directory can have any characters. New code that opens a file
by an engine path has to use `WidePath` too. Paths still go through buffers of 260 bytes in some callers: a path that is
longer isn't opened (P0111), with a line in the log. Not covered: Gear's `DiskDevice` (`CreateFileA`; whether the sound library
opens game files with it wasn't traced), and the map path given to the map editor. Bink videos get the ANSI or the short name.
Tested in the emulator, and the conversion on Wine (`tests/enhanced/native/files_test.cpp`); no game was run.

## Adding a change

1. The original function should be in `src/` and `matches`, so that a change isn't confused with a mistake.
2. Define it in `enhanced/<same path>` with the same signature. It replaces the original everywhere it is called.
   Everything it uses is the game's own; `FC4_ORIGINAL` (`enhanced/runtime/enhanced.h`) calls the function it replaces.
   Windows functions the game doesn't import are listed in `enhanced/runtime/imports.tsv`.
3. Add the row to `records/patches.tsv`, with the address, and mark the bug `fixed <patch id>`.
4. Test it in `tests/enhanced/`: where it must equal the original, and what it changes. Code that needs Windows itself is
   tested by a program in `tests/enhanced/native/` (`build.py` there), which CI runs.

The build refuses functions that can't be replaced safely: those the linker folded with others, those under 5 bytes, and
those with a branch into their first 5. A function the compiler inlined has to be replaced in its callers.

## The reconstruction in the running game

    python3 tools/build_enhanced.py --with-src       # build/pc_proto/live/XINPUT9_1_0.dll

This DLL also replaces the original with what `src/` has reconstructed, so that the reconstruction runs in the game and not
only in the emulator. It is for testing; the enhanced build doesn't need it. `count_calls=1` shows in the log which of the
functions ran, and `[patches] src/code/core/file/file.cpp=0` leaves one file to the original, to find the one at fault.

A function goes in when it `matches`, the jump fits, and it can share the game's state. The rest stays the original's, and
calls of it from `src/` go there: functions that use a variable defined in `src/`, which would be a copy of the game's; those
that install a vtable; and those that `enhanced/` replaces (`tools/live_src.py`). `redirects.tsv` next to the DLL lists what is
live, 1,585 functions at the last count. The open-source libraries aren't in it.

## Commands

For testing. With `commands=1` under `[settings]`, the game runs the lines of `fc4_command.txt` in its `Saved` folder at the start of a frame
and deletes the file. Results and errors go to `fc4_enhanced.log`. Write the file under another name and rename it, so that the game
doesn't read half of it.

| Line | |
|---|---|
| `skip` | ends the film or cutscene that plays, with its events, so that the mission goes on. A film that is still loading is ended at its first frame |
| `lua <code>` | runs it in the game's script system. What it returns, a number or a string, is logged |
| `coop` | in a campaign started online: `coop allow`, then `coop open`, lets a second player in; `coop join` looks for an open campaign, and `coop find` does so from the main menu; `coop close`, `coop cancel`. Alone it shows the state |
| `invite <name>` | invites a player of the server to the match or campaign, as "Invite To Game" on the page of friends does ([online.md](online.md#friends-and-invitations)) |
| `maxdt <seconds>` | the longest a frame may count, 0.1 in the game. With 2, a cutscene keeps to real time at half a frame a second |

The scripts' functions are the game's own, about a thousand: `CAPI_Pawn`, `CAPI_Player`, `CAPI_Entity` and many without a table. Ids are strings.
A weapon is made first, and is there some frames later:

    lua W = CAPI_Pawn.SpawnWeapon(GetLocalPlayerId(), "7869998772379")
    lua CAPI_Pawn.SetNoWeaponMode(GetLocalPlayerId(), false, false)
    lua CAPI_Pawn.AddWeapon(GetLocalPlayerId(), W, true)
    lua CAPI_Pawn.RefillWeaponAmmo(GetLocalPlayerId(), "7869998772379", 90, true)

7602852352217 is a pistol, 7869998772379 a submachine gun, 7676407210732 a launcher, 7653034129031 a bow. `SetNoWeaponMode`
is for missions without weapons, like the first: `AddWeapon` does nothing there otherwise. That mission turns the mode on again as it
begins, so if no weapon comes, send the last three lines again. Starting in a world from the command line
(`-world fcc_main`) crashes in `CFireGameMessageBox::UpdateText`; why hasn't been looked into.

## Checked

In play, with the prototype under Wine 9 on 2 processors and a software renderer ([boot.md](boot.md)), from the start to the
first scene of the campaign, and the picture is right:

| DLL | Live | Ran |
|---|---|---|
| enhanced | 168 functions (72 more are for Vulkan, which is off) | up to the main menu; an earlier one with 124 loaded the campaign |
| `--with-src` | 1,585 of `src/` and the same 168 | 733 of `src/`, from 125 files, and 97 of `enhanced/`, up to the first scene |

As the player, with `--with-src`, in the first mission:

| What | Set or predicted | Measured in the game |
|---|---|---|
| A mouse count, right, left, up and down, one at a time or 300 at once | 0.0099 degrees | 0.009900 |
| The same in the sights of the submachine gun | 0.0099 | 0.00989 on average of 12 turns; the sway moves the view by up to 0.15 degrees a frame |
| Field of view at `fov=120`, 4:3 picture | 104.8 degrees | 104.7, from how far the picture moves in a turn |

Walking, crouching, firing and reloading work. So does a match of two copies
through the project's own server ([online.md](online.md)). Sound plays, and players hear each other
([audio.md](audio.md)). The campaign saves and is continued from its save, as files in `Saved\<player>\Saves`
(P0005: the game leaves saves to Uplay alone, and without it the first one crashed, B0254). Vehicles, scopes, enemies, Vulkan and Reflex are
unchecked. One start in about fifteen stayed black for the 90 seconds it was
watched, before the pacer's wait was taken out of the loading budget ([frame-rate.md](frame-rate.md)); it hasn't come back,
but that this was the cause isn't proven. Loading is slower with `--with-src` and `count_calls=1`.

CI starts the original exe on Windows with the enhanced DLL, without the game's data. With neither a Uplay nor a Steam client it
goes past `InitializeUplayAndSteam`.
