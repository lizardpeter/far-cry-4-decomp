# Verification

A function is `matches` when it behaves as the original's machine code on the same inputs, bit for bit.

    python3 tools/fetch_originals.py pc_proto originals --only exe
    python3 tools/build_recon.py            # src/ -> build/pc_proto/recon.dll (clang, lld-link)
    python3 tests/differential/run.py --check-records

`tests/differential/harness.py` maps `FC64.dll` and `recon.dll` into one x64 emulator (Unicorn) and calls both. It
compares the result, every buffer passed by pointer and every global written; a write to a global the case doesn't
name fails it, as does a clobbered callee-saved register. `.github/workflows/differential.yml` runs it on every change,
and fails if `records/functions.tsv` claims a match that didn't pass or a function has no case.

- **Pairing is by decorated name.** clang mangles as MSVC does, so a reconstructed function has the original's symbol
  only if its parameter types are right, and the MAP gives the original's address.
- **Hybrid link.** What `src/` uses and doesn't define is the original's own function, so files can be done in any
  order.
- **File statics** use `FC4_STATIC` to get the original's plain name. Such names can repeat (`CRCtable64` does); the
  test then gives the address.
- **Floats.** The original is compiled with fast floating point. Operation order is taken from its code and results
  match bit for bit; NaN is left out, because what the original does with it is an accident of optimisation.
- **Check the tests too.** When adding a case, break the reconstruction (a constant, an operand order, a signed
  comparison) and see it fail.
