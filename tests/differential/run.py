#!/usr/bin/env python3
"""Differential tests: every reconstructed function against the original, on the same inputs.

    python3 tests/differential/run.py [--build pc_proto] [--originals originals] [-k <text>] [--module <text>]
                                      [--records | --check-records]

Cases are the CASES lists of tests/differential/test_*.py:

    {"name": "?ndRandSeed@@YAXK@Z", "ret": "void", "inputs": [[args], ...]}
    {"name": "?Foo@CBar@@QEAAHH@Z", "ret": "u32", "inputs": [fn(world) -> [args], ...],
     "fakes": {...}, "observe": {...}, "imports": {...}}

An input is a list of arguments, or a function that builds memory in a World (harness.py) and returns the arguments.
`ret`: void, bool, u8, u16, u32, u64, ptr, float, double, cstr, wstr. `fakes`, `observe`, `imports`: Machine.use.
Use cstr for a returned string literal (bytes up to NUL, or None for null), ptr when pointer identity matters.

A case passes when, for every input, both give the same result (floats bit for bit), leave the same bytes on the heap
(so in every object and buffer), write the same values to the same globals and make the same observed calls. An input
on which the original itself faults is skipped and counted; a case left with fewer than half its inputs is untestable.
DATA entries {"name", "size"[, "va"]} compare a table's contents.

--records rewrites records/functions.tsv from the result: `matches` for what passed, `compiles` for the rest src/
defines. --check-records (CI) fails if that would change it. Both require a full, passing run without filters.
"""
import argparse
import hashlib
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(Path(__file__).parent))
from harness import HEAP, CallFailed, Machine, World  # noqa: E402
from tables import parts, read_tsv, write_tsv  # noqa: E402


def show(v):
    return repr(v) if len(repr(v)) < 160 else repr(v)[:160] + "..."


def difference(a, b, canon_bytes=None):
    for what, x, y in (("result", a[0], b[0]), ("observed calls", a[3], b[3])):
        if x != y:
            fmt = (lambda v: f"{v:X}") if isinstance(x, int) else show
            return f"{what}: original {fmt(x)}, ours {fmt(y)}"
    if a[1] != b[1]:
        k = min(k for k in set(a[1]) | set(b[1]) if a[1].get(k) != b[1].get(k))
        return f"global {k:X}: original writes {a[1].get(k)}, ours {b[1].get(k)}"
    # Normalizing pointers is deterministic and depends only on the images and aligned word.
    # Equal raw blocks must remain equal. Split only on 8-byte boundaries and normalize before
    # zero-padding so a short final fragment can never become a pointer.
    if a[2] == b[2]:
        return None
    for start in range(0, max(len(a[2]), len(b[2])), 1024):
        x, y = a[2][start:start + 1024], b[2][start:start + 1024]
        if x == y:
            continue
        if canon_bytes is not None:
            x, y = canon_bytes(HEAP + start, x), canon_bytes(HEAP + start, y)
        n = max(len(x), len(y))
        x, y = x.ljust(n, b"\0"), y.ljust(n, b"\0")
        if x != y:
            i = next(i for i in range(n) if x[i] != y[i]) & ~7
            return f"heap at {HEAP + start + i:X}: original {x[i:i + 24].hex(' ', 4)}, ours {y[i:i + 24].hex(' ', 4)}"
    return None


def run_case(m, case):
    """(None or what differs, inputs used, inputs skipped)"""
    va, ours = m.vas[case["name"]][0], m.recon.exports[case["name"]]
    m.use(case.get("fakes"), case.get("observe"), case.get("imports"), case.get("real", ()))
    for f in (va, ours):  # never a stand-in for the function under test, which the linker may have folded with one
        m.fakes.pop(f, None)
    used = skipped = 0
    m.reset()

    def one(func, item):
        args = item(World(m, func == ours)) if callable(item) else item
        result = m.call(func, args, case["ret"])
        return (result, *m.effects(raw_heap=True))

    for i, item in enumerate(case["inputs"]):
        label = f"input {i}" + ("" if callable(item) else f" {show(item)}")
        try:
            a = one(va, item)
        except CallFailed as e:
            skipped += 1
            why = str(e)
            m.reset()
            continue
        m.reset()
        try:
            b = one(ours, item)
        except CallFailed as e:
            m.reset()
            return f"{label}: the original returns, ours: {e}", used, skipped
        m.reset()
        used += 1
        if d := difference(a, b, m.canon_bytes):
            return f"{label}: {d}", used, skipped
    if used * 2 < len(case["inputs"]) or not used:
        return f"untestable: the original failed on {skipped} of {len(case['inputs'])} inputs, the last: {why}", used, skipped
    return None, used, skipped


def build_state(build):
    """Don't tie an old emulator image to a different build's address table after a long run."""
    out = ROOT / "build" / build
    files = [out / "recon.dll", *parts(out / "slots.tsv"), *parts(out / "defined.tsv")]
    state = {}
    for path in files:
        if path.is_file():
            with path.open("rb") as stream:
                state[path] = hashlib.file_digest(stream, "sha256").digest()
    return state


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="pc_proto")
    ap.add_argument("--originals", default=str(ROOT / "originals"))
    records = ap.add_mutually_exclusive_group()
    records.add_argument("--records", action="store_true")
    records.add_argument("--check-records", action="store_true")
    ap.add_argument("-k", default="", help="only cases whose name contains this")
    ap.add_argument("--module", default="", help="only test files whose name contains this")
    opt = ap.parse_args()
    if (opt.records or opt.check_records) and (opt.k or opt.module):
        ap.error("--records and --check-records require a full run without -k or --module")
    before = build_state(opt.build) if opt.records or opt.check_records else None
    m = Machine(opt.build, opt.originals)
    cases, data, failed, passed, inputs, skips = {}, [], 0, set(), 0, 0
    for path in sorted(Path(__file__).parent.glob("test_*.py")):
        if opt.module not in path.stem:
            continue
        spec = importlib.util.spec_from_file_location(path.stem, path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        for c in mod.CASES:
            if c["name"] in cases:
                sys.exit(f"{path.name}: a second case for {c['name']}")
            cases[c["name"]] = c
        data += getattr(mod, "DATA", [])
    for d in data:
        va = d.get("va") or m.vas[d["name"]][0]
        if m.read(va, d["size"]) != m.read(m.recon.exports[d["name"]], d["size"]):
            failed += 1
            print(f"FAIL  {d['name']}: contents differ")
    for name, case in cases.items():
        if opt.k not in name:
            continue
        if name not in m.recon.exports or name not in m.vas:
            why, used, skipped = "not defined by " + ("src/" if name in m.vas else opt.build), 0, 0
        else:
            why, used, skipped = run_case(m, case)
        inputs, skips = inputs + used, skips + skipped
        if why:
            failed += 1
            print(f"FAIL  {name}: {why}")
        else:
            passed.add(name)
    defined = {r["name"]: r for r in read_tsv(ROOT / "build" / opt.build / "defined.tsv")
               if r["kind"] == "function" and r["va"]}
    untested = sorted(set(defined) - set(cases))
    if untested and not (opt.k or opt.module):
        print(f"{len(untested)} functions compile without a case: " + ", ".join(untested[:8])
              + (" ..." if len(untested) > 8 else ""))
    if (opt.records or opt.check_records) and not failed:
        if before != build_state(opt.build):
            sys.exit("cannot verify records: the build changed during the run")
        if not cases:
            sys.exit("cannot verify records: no differential cases found")
        if not passed.issubset(defined):
            sys.exit("cannot verify records: defined.tsv is missing tested functions; rebuild with tools/build_recon.py")
        path = ROOT / "records" / "functions.tsv"
        header = ("build", "va", "status", "src", "note")
        rows = [tuple(r[k] for k in header) for r in read_tsv(path)]
        notes = {(build, va): note for build, va, _, _, note in rows}
        keep = [r for r in rows if r[0] != opt.build]
        new = {}
        for n, r in defined.items():
            va = r["va"].split(",")[0]
            if n in passed or va not in new:
                note = cases.get(n, {}).get("note", "") or notes.get((opt.build, va), "")
                new[va] = (opt.build, va, "matches" if n in passed else "compiles", r["src"], note)
        expected = sorted(keep + list(new.values()))
        if opt.records:
            write_tsv(path, header, expected)
        elif rows != expected:
            failed += 1
            print("FAIL  records/functions.tsv isn't what the tests show: run tests/differential/run.py --records")
    print(f"{opt.build}: {len(passed)} functions match on {inputs:,} inputs ({skips:,} skipped: the original faults), "
          f"{len(data)} tables compared, {failed} failure(s)")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
