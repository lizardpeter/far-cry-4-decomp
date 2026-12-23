# Ghidra pipeline

`.github/workflows/ghidra.yml`, on Ghidra **12.2** (needs JDK 25), for builds with `analyze = true` or named in a
manual run: extract PDB/MAP tables if they aren't committed, analyse, export, decompile in shards, commit
`analysis/<build>/`. One commit and push per build. Set `analyze` back to `false` once a build's analysis is in.

`ghidra_symbols` in `target.toml` chooses what Ghidra is told:

- `names`: `ApplySymbols.java` creates and names every function known from the PDB, MAP and `.pdata`.
- `full`: the same, and Ghidra's own analyzer reads the PDB (types, parameters, locals). At this size it may exceed the
  runner's memory or time.
- `blind`: only what the exe gives, to score the matcher.

`tools/ghidra/install.sh` adds to the release:

- three fixes to its PDB reader (`tools/ghidra/patches`): big-endian bit-fields, enum base types, an alignment check;
- the language `PowerPC:BE:64:Xenon-32addr` (AltiVec and VMX128; `tools/ghidra/xenon`), checked against Xenia's
  instruction table by `.github/workflows/xenon-language.yml`.

Differences from the sibling repos, because these programs are ten times their size:

- `disasm.tar.xz.part-*` instead of loose `.asm` files (`cat disasm.tar.xz.part-* | tar xJ`);
- the graph import set is built into `build/graph` and uploaded by CI, not committed (`python3 tools/graph/sync.py`);
- Ghidra's own `types.h` is not exported: `pdb/types/` is complete.
