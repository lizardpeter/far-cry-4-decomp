# Identifying functions across builds

## By original name: `tools/match/symbols.py`

`pc_proto`'s MAP and the Xbox 360 PDBs both hold decorated names. They differ only where the platform does: `__ptr64`
on pointers, the width of `size_t`, and the allocation constants in `ndVectorTracker`. With those removed, a pair is
written to `analysis/pc_proto/match/symbols.tsv` when the name is unique on both sides.

Result: 160,184 of the 228,471 decorated functions in the PC MAP are in `x360_release` (157,332 by their full
signature, the rest by qualified name with a single overload on each side), at 119,907 of its 173,028 function
addresses. 142,377 of the rows have an original source file. What remains includes compiler-generated code
(static initialisers, deleting destructors), PC-only code and libraries built differently.

The name identifies the function. It does not say the code is the same: the builds are four weeks and a platform apart.

## By content

For a build without symbols, `tools/match/match.py` starts with strings, numeric constants and registration
tables, then pairs callers and callees using the call graphs. The reference supplies names for the output.
The matcher discards target names and source paths. On Xbox 360 it removes register save and restore helpers
using `xenon_helpers.tsv`. Those shared prologues otherwise make unrelated functions look alike.

### Xbox 360 validation

The test predicts identities in `x360_master` from `x360_release`, then checks the predictions against
the PDBs. Both builds came from the same source tree. The target inventory and call graph came from an
analysis with symbols, so this measures identification given those function boundaries. It does not test
function discovery on a stripped binary or predict accuracy on the final PC build.

| Mode | Pairs | Agree | Disagree | Unknown | Precision |
|---|---:|---:|---:|---:|---:|
| Same compiler, any shared name | 66,942 | 65,756 | 968 | 218 | 98.55% |
| Same compiler, exact symbol | 66,942 | 60,906 | 1,860 | 4,176 | 97.04% |
| Body anchors, any shared name | 73,215 | 71,642 | 1,228 | 345 | 98.31% |
| Body anchors, exact symbol | 73,215 | 66,405 | 2,275 | 4,535 | 96.69% |

Of 170,948 eligible target functions, the two runs paired 39.2% and 42.8%. A folded address counts once,
even when it has many names. A pair agrees when the two sets of names intersect. The stricter check uses
only MAP or decorated PDB symbols, so two overloads with the same qualified name can disagree. Missing
names on either side put a pair in the unknown column. Precision is agreements divided by agreements plus
disagreements. Confidence in a prediction describes its evidence and is not a measured probability.

Use `--body-anchors` to expand the candidate list when both builds use the same architecture and compiler.
It uses the Ghidra body size and recorded 16-digit SHA-256 prefix, unique on both sides, for bodies of at
least 24 bytes. It runs after the string, constant and registration checks and before graph propagation.
Unrelated functions can compile to identical bytes. These candidates need review and do not establish
a differential `matches` result.

### Reproduce

Install `pefile` and use Python 3.11 or newer. The Xbox 360 comparison uses its own PowerPC decoder.
The matcher checks the executable digests against `target.toml`. Use a separate output directory for each run.

    python3 tools/fetch_originals.py x360_release originals --only exe
    python3 tools/fetch_originals.py x360_master originals --only exe
    python3 tools/match/match.py x360_release x360_master --same-compiler --output build/by-content
    python3 tools/match/match.py x360_release x360_master --same-compiler --body-anchors --output build/by-body

For each directory, run the validator once with names and once with exact symbols. The reports retain
the methods and addresses for disagreed and unverifiable pairs as well as one shared name for each agreement.

    for dir in build/by-content build/by-body; do
        python3 tools/match/validate.py x360_release x360_master --matches "$dir/functions.tsv" --report "$dir/names.tsv"
        python3 tools/match/validate.py x360_release x360_master --matches "$dir/functions.tsv" --symbols-only --report "$dir/symbols.tsv"
    done
