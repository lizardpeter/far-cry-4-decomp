#!/usr/bin/env python3
"""Link a build that has decorated names (a linker MAP) to a PDB build by those names.

    python3 tools/match/symbols.py <reference-build> <build>

The same function has nearly the same decorated name on Xbox 360 and x64: x64 marks every pointer `__ptr64` (an E in
the code), size_t is unsigned __int64 rather than unsigned int, and the containers' ndVectorTracker argument has other
constants. Both names are undecorated and those differences removed; a pair is written only when the result is unique to one name on each side. This is an identification by the
original's own names, not a guess from code; what can still differ is the code behind a name (the builds are weeks
apart).

Writes analysis/<build>/match/symbols.tsv: va, name, ref_va, ref_name, source, line, method (`symbol`, or
`symbol-scope`: same qualified name, one overload on each side, parameter types differ).
"""
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv, write_tsv  # noqa: E402


def undecorate(names):
    names = sorted(set(names))
    out = subprocess.run(["llvm-undname"], input="\n".join(names) + "\n", capture_output=True, text=True).stdout
    lines, res, i, known = out.split("\n"), {}, 0, set(names)
    while i < len(lines) - 1:
        if lines[i] in known:
            res[lines[i]] = lines[i + 1]
            i += 2
        else:
            i += 1
    return res


TRACKER = re.compile(r"ndVectorTracker<[^<>]*>")  # its allocation constants differ by platform: <18,4,9>, <32,5,26>


def key(text):
    text = TRACKER.sub("ndVectorTracker", text)
    text = re.sub(r"\b__cdecl |\b__ptr64\b|\b(?:class|struct|union|enum) ", "", text)
    return re.sub(r"\s", "", text.replace("unsigned __int64", "unsigned int"))


def scope(text):
    """The qualified name without return type and parameters."""
    depth, end = 0, len(text)
    body = re.sub(r"\b(?:class|struct|union|enum) ", "", TRACKER.sub("ndVectorTracker", text))
    i = body.find("__cdecl ")
    if i < 0:
        return ""
    body = body[i + 8:]
    for end, c in enumerate(body):
        if c == "<":
            depth += 1
        elif c == ">":
            depth -= 1
        elif c == "(" and depth <= 0 and end:
            break
    return re.sub(r"\s", "", body[:end].replace("unsigned __int64", "unsigned int"))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    ref, tgt = sys.argv[1:]
    a = defaultdict(list)
    for r in read_tsv(ROOT / "analysis" / ref / "pdb" / "functions.tsv"):
        if r["symbol"].startswith("?"):
            a[r["symbol"]].append(r)
    b = defaultdict(set)
    for r in read_tsv(ROOT / "analysis" / tgt / "map" / "publics.tsv"):
        if "f" in r["flags"] and r["name"].startswith("?"):
            b[r["name"]].add(r["va"])
    text = undecorate(list(a) + list(b))
    rows, done = [], set()
    for method, norm in (("symbol", key), ("symbol-scope", scope)):
        left, right = defaultdict(set), defaultdict(set)
        for n in a:
            left[norm(text.get(n, n))].add(n)
        for n in b:
            right[norm(text.get(n, n))].add(n)
        for k, names in right.items():
            if not k or len(names) != 1 or len(left.get(k, ())) != 1:
                continue
            n, m = next(iter(names)), next(iter(left[k]))
            if n in done:
                continue
            done.add(n)
            r = a[m][0]
            for va in sorted(b[n]):
                rows.append((va, n, r["va"], r["name"], r["source"], r["line"], method))
    write_tsv(ROOT / "analysis" / tgt / "match" / "symbols.tsv",
              ["va", "name", "ref_va", "ref_name", "source", "line", "method"], sorted(rows))
    n = sum(1 for r in rows if r[6] == "symbol")
    print(f"{tgt}: {len(done):,} of {len(b):,} decorated functions found in {ref} ({n:,} by full name), "
          f"{sum(1 for r in rows if r[4]):,} rows with a source file")


if __name__ == "__main__":
    main()
