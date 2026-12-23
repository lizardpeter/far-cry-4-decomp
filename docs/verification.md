# Verification

A function is `matches` when it behaves as the original's machine code on the same inputs, bit for bit.

    python3 tools/fetch_originals.py pc_proto originals --only exe
    python3 tools/build_recon.py            # src/ -> build/pc_proto/recon.dll (clang 18, lld-link)
    python3 tests/differential/run.py --check-records

`tests/differential/harness.py` maps `FC64.dll` and `recon.dll` into one x64 emulator (Unicorn) and calls both. It
compares the result, the whole heap (so every object and buffer), every global written, and the allocations asked for.
A clobbered callee-saved register fails the case. `.github/workflows/differential.yml` runs it on every change, and fails
if `records/functions.tsv` isn't what the tests show: `matches` for what passed, `compiles` for the rest of `src/`.

- **Pairing is by decorated name.** clang mangles as MSVC does, so a reconstructed function has the original's symbol
  only if its parameter types are right, and the MAP gives the original's address.
- **Hybrid link.** What `src/` uses and doesn't define is the original's own function, so files can be done in any
  order.
- **One state.** A global that both images have is mirrored, so original and reconstructed code can call each other.
  Pointers into the reconstruction (functions, vtables, globals) compare equal to the original's.
- **File statics** use `FC4_STATIC` to get the original's plain name. Such names can repeat (`CRCtable64` does); the
  test then gives the address.
- **Floats.** The original is compiled with fast floating point. Operation order is taken from its code and results
  match bit for bit; NaN is left out, because what the original does with it is an accident of optimisation.
- **Check the tests too.** When adding a case, break the reconstruction (a constant, an operand order, a signed
  comparison) and see it fail.
