#!/usr/bin/env python3
"""Fail if a Ghidra export lost functions the build is known to have.

    python3 tools/ghidra/check_export.py <build-id> <functions.tsv>

Known: the PDB's and MAP's function addresses, or the exception directory's for a build without symbols. An analysis
can go wrong and still end normally (an image loaded at wrong addresses, an analyzer cutting functions short), so the
result is checked, not the exit code: at least 97% of the known addresses must be functions, and at least 95% of the
functions with exception data must have at least the size it gives.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv  # noqa: E402

a = ROOT / "analysis" / sys.argv[1]
got = {r["va"]: int(r["size"]) for r in read_tsv(sys.argv[2])}
known = {r["va"] for r in read_tsv(a / "pdb" / "functions.tsv")}
known |= {r["va"] for r in read_tsv(a / "map" / "publics.tsv") if "f" in r["flags"]}
pdata = {r["va"]: int(r["size"]) for r in read_tsv(a / "pdata.tsv") if not r["part_of"]}
known = known or set(pdata)
have = len(known & set(got))
sized = [v for v in pdata if v in got]
full = sum(1 for v in sized if got[v] >= pdata[v])
print(f"{sys.argv[1]}: {len(got):,} functions exported; {have:,} of {len(known):,} known ones ({have / len(known):.2%}); "
      f"{full:,} of {len(sized):,} at least as long as their exception data says "
      f"({full / max(len(sized), 1):.2%})")
if have < 0.97 * len(known) or full < 0.95 * len(sized):
    sys.exit("::error::the export is incomplete")
