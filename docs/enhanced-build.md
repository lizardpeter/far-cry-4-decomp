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
at the start of each. If any check fails, it replaces nothing. Uplay and Steam are not touched.

| File in the game's `bin` | |
|---|---|
| `fc4_enhanced.log` | written at every start: what was replaced, or why nothing was |
| `fc4_enhanced.ini` | optional. `[enhanced] enabled=0` turns everything off, `[patches] P0001=0` one patch, `[enhanced] count_calls=1` logs how often each replacement ran |

## Adding a change

1. The original function should be in `src/` and `matches`, so that a change isn't confused with a mistake.
2. Define it in `enhanced/<same path>` with the same signature. It replaces the original everywhere it is called.
   Everything it uses is the game's own; `FC4_ORIGINAL` (`enhanced/runtime/enhanced.h`) calls the function it replaces.
   Windows functions the game doesn't import are listed in `enhanced/runtime/imports.tsv`.
3. Add the row to `records/patches.tsv`, with the address, and mark the bug `fixed <patch id>`.
4. Test it in `tests/enhanced/`: where it must equal the original, and what it changes.

The build refuses functions that can't be replaced safely: those the linker folded with others, those under 5 bytes, and
those with a branch into their first 5. A function the compiler inlined has to be replaced in its callers.

## Checked

In the prototype's `FarCry464.exe` under Wine, with `FC64.dll` relocated: 4 functions replaced, one of them called 2,786
times, and the game reaches the same point as without the DLL (docs/boot.md). CI repeats this on Windows, with the same
result. Nothing has been checked in play yet: the game stops at its Uplay check on both.
