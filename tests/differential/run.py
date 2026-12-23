#!/usr/bin/env python3
"""Differential tests: every reconstructed function against the original, on the same inputs.

    python3 tests/differential/run.py [--build pc_proto] [--originals originals] [--check-records] [-k <text>]

Cases are the CASES lists of tests/differential/test_*.py:

    {"name": "?ndRandSeed@@YAXK@Z", "ret": "void", "inputs": [[args], ...], "globals": {"globalRandom": 4}}

A case passes when, for every input, both give the same result (floats bit for bit), leave the same bytes in every
buffer passed by pointer, and write the same bytes to the same globals. `globals` names every global a function may
write or that varies, with its size (or (size, original address) when the name isn't unique). Each input may start with
a dict {"globalRandom": bytes}: the state both sides start from. A write to any other global fails the case.
DATA entries {"name", "size"[, "va"]} compare a table's contents.

Every function src/ defines that the build has must have a case. --check-records also fails if records/functions.tsv
claims `matches` for a function that didn't pass here, or doesn't record one that did.
"""
import argparse
import importlib.util
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(Path(__file__).parent))
from harness import CallFailed, Machine  # noqa: E402
from tables import read_tsv  # noqa: E402


def show(v):
    return repr(v) if len(repr(v)) < 160 else repr(v)[:160] + "..."


def run_case(m, case):
    """None, or what differs."""
    va = m.vas[case["name"]][0]
    ours = m.recon.exports[case["name"]]
    globals_ = {}
    for g, spec in case.get("globals", {}).items():
        size, at = spec if isinstance(spec, tuple) else (spec, None)
        if at is None and len(m.vas[g]) != 1:
            return f"{g} is not unique in the MAP: give its address"
        globals_[g] = (size, at or m.vas[g][0], m.recon.exports[g])

    def one(side, func, args, state):
        for g, value in state.items():
            m.mu.mem_write(globals_[g][side], value)
        result = m.call(func, args, case["ret"])
        after = {g: m.read(v[side], v[0]) for g, v in globals_.items()}
        stray = [f"{a:X}" for a in m.undo() if not any(v[side] <= a < v[side] + v[0] for v in globals_.values())]
        return (*result, after, "writes to other globals: " + ", ".join(stray) if stray else None)

    for args in case["inputs"]:
        state = args[0] if args and isinstance(args[0], dict) else {}
        call = args[1:] if state else args
        try:
            a, b = one(1, va, call, state), one(2, ours, call, state)
        except CallFailed as e:
            m.undo()
            return f"{e}, for {show(args)}"
        for what, x, y in zip(("result", "buffers", "globals"), a, b):
            if x != y:
                return f"{what} differ for {show(args)}: original {show(x)}, ours {show(y)}"
        if a[3] or b[3]:
            return a[3] or b[3]
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="pc_proto")
    ap.add_argument("--originals", default=str(ROOT / "originals"))
    ap.add_argument("--check-records", action="store_true")
    ap.add_argument("-k", default="")
    opt = ap.parse_args()
    m = Machine(opt.build, opt.originals)
    cases, data = {}, []
    for path in sorted(Path(__file__).parent.glob("test_*.py")):
        spec = importlib.util.spec_from_file_location(path.stem, path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        for c in mod.CASES:
            if c["name"] in cases:
                sys.exit(f"{path.name}: a second case for {c['name']}")
            cases[c["name"]] = c
        data += getattr(mod, "DATA", [])
    failed, passed, inputs = 0, set(), 0
    for d in data:
        va = d.get("va") or m.vas[d["name"]][0]
        if m.read(va, d["size"]) != m.read(m.recon.exports[d["name"]], d["size"]):
            failed += 1
            print(f"FAIL  {d['name']}: contents differ")
    for name, case in cases.items():
        if opt.k not in name:
            continue
        why = run_case(m, case) if name in m.recon.exports else "not in the reconstruction"
        inputs += len(case["inputs"])
        if why:
            failed += 1
            print(f"FAIL  {name}: {why}")
        else:
            passed.add(name)
    defined = {r["name"]: r for r in read_tsv(ROOT / "build" / opt.build / "defined.tsv") if r["kind"] == "function"}
    if not opt.k:
        for n, r in defined.items():
            if r["va"] and n not in cases:
                failed += 1
                print(f"FAIL  {n}: no test case")
    if opt.check_records:
        want = {f"{m.vas[n][0]:08X}": defined[n]["src"] for n in passed}
        have = {r["va"]: r["src"] for r in read_tsv(ROOT / "records" / "functions.tsv")
                if r["build"] == opt.build and r["status"] in ("matches", "integrated")}
        for va in sorted(set(want.items()) ^ set(have.items())):
            failed += 1
            print(f"FAIL  records/functions.tsv: {va} " + ("claimed without a passing test" if va in have.items()
                                                          else "passes but isn't recorded as `matches`"))
    print(f"{opt.build}: {len(passed)} functions match on {inputs:,} inputs, {len(data)} tables compared, "
          f"{failed} failure(s)")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
