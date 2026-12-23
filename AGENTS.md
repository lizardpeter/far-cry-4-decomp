# Working in far-cry-4-decomp

Decompilation of Far Cry 4 (Dunia 2). The final target is the **latest Uplay PC release** (x64; not uploaded yet). The
layout and method follow `lizardpeter/modern-warfare-3-decomp`, which also mixes Xbox 360 PDB references with an x64
target; this repo owns its copy of the tools.

## The one rule: generated vs authored

| Kind | Where | Who writes it |
|---|---|---|
| **Generated** | `analysis/<build>/`, `STATUS.md` | Only the scripts in `tools/` (and the Ghidra workflow). Never hand-edit. |
| **Authored** | `src/`, `include/`, `enhanced/`, `tests/`, `docs/`, `records/` | People and agents. |

If a generated file is wrong, fix the script that wrote it and re-run. Don't patch the output.

| Path | Responsibility |
|---|---|
| `target.toml` | Every original build: kind, architecture, R2 keys, SHA-256, PDB identity, Ghidra settings, `analyze` flag |
| `analysis/<build>/` | PE inventory (`pe.json`, `pdata.tsv`), PDB/MAP tables (`pdb/`, `map/`), `match/`, `functions.tsv`, `pseudocode/`, `disasm.tar.xz.part-*`, `ghidra/`, `logs/` |
| `src/`, `include/` | Faithful behaviour, original quirks included, mirroring the original tree (`code/engine/...`) |
| `enhanced/` | Overrides for intentional changes, same layout as `src/`, built into a drop-in DLL (docs/enhanced-build.md) |
| `tests/differential/` | Reconstructions against the original code, in an emulator (docs/verification.md) |
| `records/` | `functions.tsv` (status), `names.tsv` (reviewed identifications), `bugs.tsv`, `patches.tsv` (what the enhanced build changes) |
| `tools/` | Fetching, inventory, PDB/MAP extraction, Ghidra scripts, matching, records check, status, graph |

Tables over 45 MB are split into `<name>.part-NN.tsv`, each with the header. Read and write every table with
`tools/tables.py`, which handles both forms.

## Addresses

Upper-case hexadecimal without `0x`, at least eight digits: Xbox 360 builds at 0x82000000 read `82B8D250`, the PC DLL
at 0x180000000 reads `18132B580`. An address belongs to its build only.

## Function status ladder

`located → named → typed → decompiled → compiles → matches → integrated`

`located` to `typed` come from `analysis/` by themselves; the rest only from `records/functions.tsv`. `matches` needs a
passing differential test against that build's original code (`tools/check_records.py`, run by CI, refuses more than
that). `STATUS.md` and the `re_fc4` graph import set are computed (`tools/status.py`, `tools/graph/sync.py`). Don't
track progress anywhere else.

How to reconstruct and test a module: `docs/module-work.md`. What the enhanced build will be: `docs/roadmap.md`.

## Identifications

Every cross-build identification records its method, evidence and confidence. Never match on address position, nor on
instruction shape across architectures. See `docs/matching.md`.

## Faithful and enhanced

`src/` is original behaviour, bugs included. Never fix a bug in `src/`: record it in `records/bugs.tsv` (anything in
the original worth fixing or improving, not only outright bugs) and fix it in `enhanced/`, listed in
`records/patches.tsv`. Where the target differs from a reference, the target is the truth.

## Originals

Never committed. They live in R2 under the keys in `target.toml`; every tool checks the SHA-256
(`python3 tools/fetch_originals.py <build> originals`). Helpers and credentials for reading the bucket are not part of
this repo.
