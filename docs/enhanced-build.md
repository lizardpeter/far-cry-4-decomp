# The enhanced build

`enhanced/` becomes one DLL, `XINPUT9_1_0.dll`, that goes in the game's `bin` folder next to the exe. Nothing on disk is
changed, and deleting it restores the original. What it will contain is in [roadmap.md](roadmap.md).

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
(`P0003`–`P0005`): `VerifyUplayDll` is a no-op, `CSteamClient::IsSteamVersion` is false, and the 35 `UPLAY_*` import
thunks go to in-process stubs, so no client and no `distribution.steam` is needed and the shipped Uplay loader is never
called.

| File in the game's `bin` | |
|---|---|
| `fc4_enhanced.log` | written at every start: what was replaced, or why nothing was |
| `fc4_enhanced.ini` | written at the first start with every setting, its range and its default (`enhanced/runtime/settings.h`). `[enhanced] enabled=0` turns everything off, `[patches] P0001=0` one patch, `[enhanced] count_calls=1` logs how often each replacement ran |

## Mouse input

P0006 makes one count turn the view by 0.036 degrees times the menu's sensitivity, always: 10,000 / sensitivity counts
for a full turn. The original did that only from 40 counts a frame, and scaled slower movement down to 0.28 of it, so
slow aiming is faster than before and the sensitivity probably wants lowering. The menu's acceleration still depends on
the frame rate ([bug B0014](../records/bugs.tsv)); leave it off.

P0020 reads mouse and keyboard with raw input on a thread of its own, at any polling rate and without a fallback to the
cursor ([input.md](input.md)). The log says `raw input: mouse` once it is registered.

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

## Checked

With the prototype's `FarCry464.exe` on Windows, `FC64.dll` relocated: 41 functions replaced by the five patches, and
the game no longer stops at `InitializeUplayAndSteam` — with neither a Uplay nor a Steam client it enters
`InitDuniaEngine` and reaches `CEngine::InitializeCore` (where a `bin` without `systemdetection64.dll` faults, since
that library is loaded by name). Nothing has been checked in play yet, and the run stops at that check without the
enhanced DLL on both Windows and Wine (docs/boot.md). CI repeats the Windows start.
