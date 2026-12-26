#!/usr/bin/env python3
"""Tests of the enhanced build's replacements, in the emulator of tests/differential.

    python3 tools/build_enhanced.py && python3 tests/enhanced/run.py [--build pc_proto] [--originals originals] [-k <text>]

Cases are the CASES lists of tests/enhanced/test_*.py: {"name", "ret", "same": [...], "check": fn(call)}.

- `same`: inputs, as in tests/differential, on which the replacement must behave exactly as the original.
- `check(call)`: the intended change. `call(args)` runs the replacement and `call(args, original=True)` the original;
  both return the result, floats as floats, and leave the observed calls in `call.observed`, the bytes written to the
  images in `call.globals` ({address: byte}) and the test's memory in `call.heap`. It asserts. `call.machine` is the
  Machine, for a check that makes many calls in a row.

Every replaced function needs a case with a `check`; it can have several, in several files.
"""
import argparse
import importlib.util
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests" / "differential")]
from harness import Machine, World  # noqa: E402
from run import difference  # noqa: E402
from tables import read_tsv  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="pc_proto")
    ap.add_argument("--originals", default=str(ROOT / "originals"))
    ap.add_argument("-k", default="", help="only cases whose name contains this")
    ap.add_argument("--module", default="", help="only test files whose name contains this")
    opt = ap.parse_args()
    # Unicorn cannot execute YMM instructions. Keep the release DLL intact
    # for the Windows and Vulkan jobs and exercise AVX2 on the host.
    if not opt.k and not opt.module:
        subprocess.run([sys.executable, ROOT / "tests/simd/run.py"], check=True)
    subprocess.run([sys.executable, ROOT / "tools/build_enhanced.py", "--build", opt.build,
                    "--originals", opt.originals, "--emulator"], check=True)
    m = Machine(opt.build, opt.originals, enhanced=True, enhanced_dir="enhanced-emulator")
    cases, failed = {}, 0
    for path in sorted(Path(__file__).parent.glob("test_*.py")):
        if opt.module not in path.stem:
            continue
        spec = importlib.util.spec_from_file_location(path.stem, path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        for c in mod.CASES:
            cases.setdefault(c["name"], []).append(c)
    replaced = [r["name"] for r in read_tsv(ROOT / "build" / opt.build / "enhanced" / "redirects.tsv")]
    emulated = {r["name"] for r in read_tsv(ROOT / "build" / opt.build / "enhanced-emulator" / "redirects.tsv")}
    if emulated != set(replaced):
        sys.exit(f"Emulator and production redirects differ: {emulated ^ set(replaced)}")
    for name in replaced:
        if not opt.module and name not in cases or name in cases and not any("check" in c for c in cases[name]):
            failed += 1
            print(f"FAIL  {name}: replaced without a test")
    for name in cases:
        if name not in replaced:
            failed += 1
            print(f"FAIL  {name}: tested but not replaced")
    for name, case in [(n, c) for n, several in cases.items() for c in several]:
        if name not in replaced or opt.k not in name:
            continue
        va, ours = m.vas[name][0], m.recon.exports[name]
        m.use(case.get("fakes"), case.get("observe"), case.get("imports"), case.get("real", ()))

        def run(func, item):
            m.reset()
            result = m.call(func, item(World(m)) if callable(item) else item, case["ret"])
            out = (result, *m.effects())
            m.reset()
            return out

        def seen(func, item):
            result, globals_, heap, observed = run(func, item)
            mine = range(m.recon.base, m.recon.base + m.recon.size)  # what only the enhanced build has isn't the game's
            return result, {a: b for a, b in globals_.items() if a not in mine}, heap, observed

        def call(item, original=False):
            v, call.globals, call.heap, call.observed = run(va if original else ours, item)
            return struct.unpack("<f", struct.pack("<I", v))[0] if case["ret"] == "float" else v

        call.machine = m
        for i, item in enumerate(case.get("same", [])):
            if d := difference(seen(va, item), seen(ours, item)):
                failed += 1
                print(f"FAIL  {name}: input {i} should behave as the original: {d}")
                break
        try:
            case.get("check", lambda _: None)(call)
        except AssertionError as e:
            failed += 1
            print(f"FAIL  {name}: {e or 'the intended change is missing'}")
    print(f"{opt.build}: {len(replaced)} replaced functions, {failed} failure(s)")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
