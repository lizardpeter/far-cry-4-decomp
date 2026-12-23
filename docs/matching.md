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

## By content: `tools/match/match.py`

For a build without names (the target): strings, distinctive constants, registration tables, then propagation through
the call graph, with structural checks. Taken from modern-warfare-3-decomp, where it scored 99.4% precision on its
ground-truth pair. It has **not been validated here yet**. Before it is used on the target it must be scored on a pair
with known names (`tools/match/validate.py`): `x360_master` analysed blind against `x360_release`.
