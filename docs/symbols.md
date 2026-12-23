# Symbols

`tools/pdb/extract.py` writes everything below; its docstring lists the files.

| | `x360_release` | `x360_master` | `pc_proto` |
|---|---:|---:|---:|
| Function addresses | 231,004 | 176,000 | 173,028 |
| Function names (folded ones included) | 299,082 | 234,527 | |
| ... with their decorated name | 256,446 | 211,151 | |
| ... with a source file | 241,925 | 175,441 | |
| Functions with named, typed parameters | 144,517 | 119,843 | |
| Types / template instances | 83,647 / 68,757 | 74,539 / 53,320 | |
| Source files named | 13,462 | 10,687 | |

## What needed care

- **LLVM can't open the originals.** The PDBs are 360-466 MB with 1 KB blocks, and the stream directory then needs
  more than one block of block numbers, which LLVM refuses. `tools/pdb/repack.py` rewrites the container with 4 KB
  blocks and checks that every stream is unchanged.
- **Identical code folding** can give one address many names, but one line-table entry, the kept copy's.
  `functions.tsv` has a row per name. A folded function keeps the line table's file only if its class has other,
  unfolded code there; otherwise it gets its class's most common file without a line, or no source. Treat the source of
  a folded function as likely, not certain.
- **Types** come from resymc, not Ghidra: all of them rebuild. Layouts are Xbox 360's (4-byte pointers, big-endian
  bit-fields); x64 layouts differ wherever a type holds a pointer, a `size_t`, or an `ndVector` of them.
- **The exe's CodeView age is 1, the PDB's own 2**: the PDB was written once more after the link. GUIDs agree.
- Parameter types are resolved from the type records, because the symbol dump cuts names at 32 characters.
