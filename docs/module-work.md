# Reconstructing a module

How to take a source file from `analysis/` to `matches`. The method behind the tests is in [verification.md](verification.md).

## Read

`python3 tools/show.py` with `file`, `fn --x360`, `type`, `sym`, `vtable`, `callers`, `data` prints what is known about a
file, function, type, symbol, class, or address. The PC disassembly is the truth. The PC pseudocode is a guide to it, and
the Xbox 360 pseudocode and types supply names of members, parameters and locals. Beware:

- Xbox 360 layouts have 4-byte pointers and `ndVectorTracker<18,4,9>`; on PC a vector is 16 bytes. Derive x64 offsets
  from PC code and pin them with `FC4_OFFSET` and `FC4_SIZE`.
- The PC build is newer than either Xbox 360 build in places, and lacks debug parameters (allocation tags).
- The linker folded identical functions. `show.py file` lists each matched name, so several rows can share a PC address.
  `show.py fn <address>` uses the first match. To see a folded twin's source line, Xbox 360 parameters and pseudocode,
  use its qualified name, e.g. `show.py fn 'CBinaryNodeV2::LoadFromFile' --x360`. The shared PC body can still carry
  another name. `show.py sym <address>` lists all MAP symbols at the address.
- What the Xbox 360 PDB has and the PC build doesn't was inlined or compiled out. Its body is still needed inside its
  callers.

## Write

- `src/<original path>.cpp`, functions in original line order, each under `// <VA>  <source>:<line>`. Headers mirror the
  original tree under `include/`. Original names; anything we had to name says so.
- Write it as the original source would read: real classes, members, loops and early returns, not decompiler output. No
  raw offset arithmetic where a member can be declared. Unknown members are `unk_<offset>` padding.
- Exactly the original behaviour, bugs included. Comments only for what the code can't say.
- Types: `uint32` is `unsigned long`, `size_t` parameters are `uint64`. The build stops when a prototype doesn't decorate
  as the original's.
- Anything not reconstructed yet is declared and called: it resolves to the original's code. Globals: `FC4_EXTERN`,
  `FC4_EXTERN_MEMBER`, `FC4_EXTERN_STATIC` (`include/fc4.h`). Once a file under `src/` owns a variable, define it there.
  File statics we define use `FC4_STATIC`.
- Small inlined members in headers are `__forceinline`, so they aren't emitted as functions of their own.

## Test

Cases go in `tests/differential/test_<module>.py` (see the header of `run.py`; `test_core_strings_pathid.py` and
`test_core_containers_vector.py` are examples).

    python3 tools/build_recon.py && python3 tests/differential/run.py --module <module>

- Inputs reach every branch: boundaries, empty, null where the original accepts it, plus a few dozen to a few hundred
  seeded random ones. Seed inside `setup`, because it runs once for each side.
- Everything written to globals and the heap is compared, and so are allocation requests. Use `fakes` for the OS, files
  and devices, and `observe` where the order or arguments of calls matter.
- Then break the reconstruction (a constant, a comparison, an offset, a dropped call) and see the case fail. A case that
  survives that is not evidence.
- A function that can't be tested well stays `compiles`, without a case. Never weaken a case to make it pass: a
  difference is a mistake in the reconstruction until the disassembly shows otherwise.

`records/functions.tsv` is written by `run.py --records`, never by hand.

## Record

Anything in the original worth fixing or improving goes to `records/bugs.tsv`. That includes whatever stands in the way
of the enhanced build ([roadmap.md](roadmap.md)): frame-rate dependence, added latency, fixed limits, clamped or rounded
input. How a subsystem works, when that isn't clear from its code, goes to `docs/<topic>.md`, short.
