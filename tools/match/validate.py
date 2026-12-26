#!/usr/bin/env python3
"""Score cross-build predictions against the names held out from matching.

    python3 tools/match/match.py x360_release x360_master --same-compiler --output build/validation
    python3 tools/match/validate.py x360_release x360_master --matches build/validation/functions.tsv

A folded address can have several names. Count it once if the sets intersect. Use --symbols-only to
require an exact MAP or PDB symbol instead of accepting a shared qualified name across overloads.
--report FILE writes the address pairs and their verdicts for inspection.
"""
import argparse
import collections
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv, write_tsv  # noqa: E402


def names(build, symbols_only=False):
    out = collections.defaultdict(set)
    for r in read_tsv(ROOT / "analysis" / build / "map" / "publics.tsv"):
        if "f" in r["flags"] and r["name"]:
            out[r["va"]].add(r["name"])
    for r in read_tsv(ROOT / "analysis" / build / "pdb" / "functions.tsv"):
        if r["symbol"]:
            out[r["va"]].add(r["symbol"])
        if not symbols_only and r["name"]:
            out[r["va"]].add(r["name"])
    return out


VERDICTS = ("agree", "disagree", "unverifiable")


def comparisons(rows, ref_id, ref, target):
    """Require a one-to-one function table and retain one example of a shared name."""
    seen_target, seen_ref = set(), set()
    for row in rows:
        t, r = row["target_va"], row["ref_va"]
        if row["ref_build"] != ref_id:
            raise ValueError(f"expected reference {ref_id}, found {row['ref_build']}")
        if t in seen_target or r in seen_ref:
            raise ValueError(f"duplicate target or reference in pair {t}, {r}")
        seen_target.add(t)
        seen_ref.add(r)
        a, b = target.get(t), ref.get(r)
        common = min(a & b, default="") if a and b else ""
        column = 2 if not (a and b) else int(not common)
        yield row, column, common
    if not seen_target:
        raise ValueError("no predictions to validate")


def score(rows, ref_id, ref, target, *, report=None, target_id="", criterion="name"):
    """Tally correct, incorrect and unverifiable pairs, optionally streaming the evidence to a table."""
    counts = collections.defaultdict(lambda: [0, 0, 0])

    def results():
        for row, column, common in comparisons(rows, ref_id, ref, target):
            counts[row["method"]][column] += 1
            yield (target_id, row["target_va"], ref_id, row["ref_va"], row["method"], row.get("confidence", ""),
                   criterion, VERDICTS[column], common)

    if report is not None:
        write_tsv(report, ("target_build", "target_va", "ref_build", "ref_va", "method", "confidence",
                           "criterion", "verdict", "shared_name"), results())
    else:
        collections.deque(results(), maxlen=0)
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ref")
    parser.add_argument("target")
    parser.add_argument("--matches", type=Path)
    parser.add_argument("--symbols-only", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    path = args.matches or ROOT / "analysis" / args.target / "match" / "functions.tsv"
    if args.report and args.report.resolve() == path.resolve():
        parser.error("choose a report path separate from the predictions")
    ref, target = (names(build, args.symbols_only) for build in (args.ref, args.target))
    if not ref or not target:
        parser.error("both builds need MAP or PDB function names for validation")
    try:
        counts = score(read_tsv(path), args.ref, ref, target, report=args.report, target_id=args.target,
                       criterion="symbol" if args.symbols_only else "name")
    except ValueError as e:
        parser.error(f"{path}: {e}")
    total = list(map(sum, zip(*counts.values())))
    for method, (ok, bad, unknown) in sorted(counts.items()) + [("all", total)]:
        precision = f"{100 * ok / (ok + bad):.2f}%" if ok + bad else "n/a"
        print(f"{method:22} correct {ok:6}  wrong {bad:5}  unverifiable {unknown:5}  precision {precision:>7}")


if __name__ == "__main__":
    main()
