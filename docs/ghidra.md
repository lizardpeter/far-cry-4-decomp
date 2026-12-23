# Ghidra pipeline

`.github/workflows/ghidra.yml` (each build runs `ghidra-build.yml` on its own), on Ghidra **12.2** (needs JDK 25), for builds with `analyze = true` or named in a
manual run: extract PDB/MAP tables if they aren't committed, analyse, export, decompile in shards, commit
`analysis/<build>/`. One commit and push per build. Set `analyze` back to `false` once a build's analysis is in.

`ghidra_symbols` in `target.toml` chooses what Ghidra is told:

- `names`: `ApplySymbols.java` creates and names every function known from the PDB, MAP and `.pdata`.
- `full`: the same, and Ghidra's own analyzer reads the PDB (types, parameters, locals): 59 minutes and 2.8 GB of heap
  for `x360_master`.
- `blind`: only what the exe gives, to score the matcher.

`tools/ghidra/install.sh` adds to the release:

- a fix to its PE importer (`pe-unaligned-sections.patch`). Ghidra 12.2 rounds section addresses up to the header's
  section alignment; Xbox 360 images declare 64 KB but place sections off it, so `.text` landed at another address and
  only 209 of 231,004 functions got their names, with no error. 12.1.4 used the addresses as written;
- three fixes to its PDB reader (`tools/ghidra/patches`): big-endian bit-fields, enum base types, an alignment check;
- the language `PowerPC:BE:64:Xenon-32addr` (AltiVec and VMX128; `tools/ghidra/xenon`), checked against Xenia's
  instruction table by `.github/workflows/xenon-language.yml`.

An analysis that ends normally can still be wrong, so the result is checked: `ApplySymbols.java` aborts if known
functions lie outside code, and `tools/ghidra/check_export.py` fails the run if known functions are missing or cut
short. `logs/heap.log` records what fills the Java heap.

With symbols, "Create Address Tables" is off: every function is known, and that analyzer exhausted a 13 GB heap on
`pc_proto`. Without it the same analysis stays under 0.5 GB. The target will have no symbols, so that has to be solved, not switched off, before it is analysed.

| Build | Symbols | Analysis | Functions | Known ones found | Not decompiled |
|---|---|---:|---:|---:|---:|
| `pc_proto` | names | 23 min | 173,028 | 173,028 of 173,028 | 2 |
| `x360_master` | full PDB | 59 min | 176,838 | 175,999 of 176,000 | 3 |
| `x360_release` | full PDB | 1 h 32 min | 234,064 | 231,003 of 231,004 | 9 |

Differences from the sibling repos, because these programs are ten times their size:

- `disasm.tar.xz.part-*` instead of loose `.asm` files (`cat disasm.tar.xz.part-* | tar xJ`);
- the graph import set is built into `build/graph` and uploaded by CI, not committed (`python3 tools/graph/sync.py`);
- Ghidra's own `types.h` is not exported: `pdb/types/` is complete.
