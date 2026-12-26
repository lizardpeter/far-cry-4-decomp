# Verification

A function is `matches` when it behaves as the original's machine code on the same inputs, bit for bit.

    python3 tools/fetch_originals.py pc_proto originals --only exe
    python3 tools/build_recon.py            # src/ -> build/pc_proto/recon.dll (clang 18, lld-link)
    python3 tests/differential/run.py --check-records

`tests/differential/harness.py` maps `FC64.dll` and `recon.dll` into one x64 emulator (Unicorn) and calls both. It
compares the result, the whole heap (so every object and buffer), every global written, and the allocations asked for.
A clobbered callee-saved register fails the case. `.github/workflows/differential.yml` runs it on every change, and fails
if `records/functions.tsv` isn't what the tests show: `matches` for what passed, `compiles` for the rest of `src/`.

Use `--module` or `-k` to investigate individual cases. Both `--records` and `--check-records` require an unfiltered
run so that skipped modules keep their verified status. The runner compares the DLL, slots and symbol table
digests before and after testing. If the build changes or a case or data comparison fails, it leaves the records
untouched. Run `python3 -m unittest discover -s tests` to check the tooling without the original binaries.

- **Pairing is by decorated name.** clang mangles as MSVC does, so a reconstructed function has the original's symbol
  only if its parameter types are right, and the MAP gives the original's address.
- **Hybrid link.** What `src/` uses and doesn't define is the original's own function, so files can be done in any
  order.
- **One state.** A global that both images have is mirrored, so original and reconstructed code can call each other.
  Pointers into the reconstruction (functions, vtables, globals) compare equal to the original's.
- **String results.** Use `ptr` when the address matters. Use `cstr` for a literal whose bytes are the result,
  such as a texture format name. A null pointer differs from an empty string.
- **File statics** use `FC4_STATIC` to get the original's plain name. Such names can repeat (`CRCtable64` does); the
  test then gives the address.
- **Floats.** The original is compiled with fast floating point. Operation order is taken from its code and results
  match bit for bit; NaN is left out, because what the original does with it is an accident of optimisation.
- **Check the tests too.** When adding a case, break the reconstruction (a constant, an operand order, a signed
  comparison) and see it fail.

## Function-local statics on the PC prototype

A static inside a function can have three symbols. The object holds the value, a guard records initialization,
and an exit callback destroys the object. Clang keeps many of these symbols private to the object file. Its block
and guard numbers can differ from the PC MAP because the original compiler combined several source files.

`tools/init_locals.py` lists the reviewed pairs by source file. To add a pair, check the PC instructions that
read or write the object and guard, and the callback address passed to `atexit`. Compare their MAP names with
`llvm-nm` on the corresponding compiler output under `build/pc_proto/obj/`. Record the instruction addresses
alongside the mapping. Exercise first use, subsequent use and any registered exit handler in the differential tests.

For these files `tools/build_recon.py` links copies under `build/pc_proto/locals/` with the selected symbols
exported under their MAP names. The compiler outputs remain reusable. A missing or ambiguous definition stops
the build. Other targets use their original object files.

## Folded addresses and destructors

The runner counts tested symbols. The ledger counts distinct addresses within a build. When several methods
share one address, the passing case names the source of the verified implementation. Other exported aliases
of that address can have different coverage.

For a scalar deleting destructor, test both destruction in place (flag 0) and destruction with deallocation
(flag 1). Check the final vtable on the first path and which allocator receives the object on the second.
These cases cover scalar deletion only. A secondary base may have its own entry point that adjusts the object
pointer, as in `test_graphicstoolbox_lifetime.py`.

Clang 18 can emit a trap for the deleting destructor of an abstract class. Check for a concrete class at
the same original address before selecting the symbol to test. The archive shader loader is one such class.
An abstract entry with no tested implementation stays at `compiles`.

## Dynamic type metadata

`src/code/core/basic/typehierarchies.cpp` groups the metadata methods of types whose complete class
layouts are still unknown. Each row gives the class name, its parent in the runtime type hierarchy,
the number of IDs including its own, and the PC addresses of the static and virtual getters in that
order. The declarations describe only the metadata. Never instantiate these partial classes or infer
their field offsets from this translation unit.

A `TYPE_BRANCH` calls a parent getter declared by its decorated name. The hybrid link resolves it
to the existing definition when available and otherwise to the original. A `TYPE_CHILD` inherits
the metadata from another row above it. Both use the existing implementation in `dynamictype.h`.

Before adding a row, check the static getter's parent call, class name string and cache symbol against
the PC MAP. Check that the virtual entry jumps to that same getter. The template argument of the
cache gives the depth. When moving a type to its own header, remove the row, move its tests to the
module and convert any remaining direct children to branches with an imported parent.

The differential cases exercise an empty cache, an initialized parent with distinct IDs and an
already initialized child. They compare the returned address, the writes to the cache, and calls
to set string IDs and register exit callbacks. The MAP tests check both entry addresses and the
cache depths. Run the focused checks with

    python3 -m unittest discover -s tests -p test_typehierarchies.py
    python3 tests/differential/run.py --module core_typehierarchies
