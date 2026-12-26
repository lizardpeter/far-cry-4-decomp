#!/usr/bin/env python3
"""Everything known about a source file, a function or a type.

    python3 tools/show.py file code/core/file/archive.cpp      its functions: PC address, Xbox 360 address, size, callees
    python3 tools/show.py fn 180062530 [...]                   one function: names, parameters, pseudocode, disassembly
    python3 tools/show.py fn 'CPathID::SetContentPrivate'      the same by qualified name (every overload)
    python3 tools/show.py find 'SwapChain'                     PC functions whose decorated name or source contains a text
    python3 tools/show.py type CNomadArchive [...]             a class, struct or enum with offsets and sizes
    python3 tools/show.py callers 180062530                    who calls it
    python3 tools/show.py sym '@CPathID@@'                     MAP symbols (globals, vtables too) by text or by address
    python3 tools/show.py vtable CNomadArchive                 a class's vtables, slot by slot
    python3 tools/show.py data 1825b1600 256                   bytes of the original, as hex, floats and text

    --x360   for `fn`: also the Xbox 360 Release pseudocode, which has the original type and member names

Type layouts are Xbox 360's (4-byte pointers): x64 offsets differ after the first pointer. Take them from the PC code.
The first `fn` unpacks the disassembly into build/disasm (500 MB).
"""
import re
import signal
import struct
import subprocess
import sys
from collections import defaultdict
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
signal.signal(signal.SIGPIPE, signal.SIG_DFL)
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv  # noqa: E402
from ghidra.publish import safe  # noqa: E402

PC, X360 = ROOT / "analysis/pc_proto", ROOT / "analysis/x360_release"
DISASM = ROOT / "build/disasm"


def functions():
    return {r["va"]: r for r in read_tsv(PC / "functions.tsv")}


def symbols():
    return read_tsv(PC / "match/symbols.tsv")


def unpack():
    if not (DISASM / "done").exists():
        DISASM.mkdir(parents=True, exist_ok=True)
        cat = subprocess.Popen(["cat", *sorted(map(str, PC.glob("disasm.tar.xz.part-*")))], stdout=subprocess.PIPE)
        subprocess.run(["tar", "-xJ", "-C", str(DISASM)], stdin=cat.stdout, check=True)
        (DISASM / "done").write_text("")


@lru_cache(8)
def parts_of(path):
    return [p.read_text(errors="replace")
            for p in sorted([path] if path.exists() else path.parent.glob(path.name + ".part-*"))]


def block(path, mark, va):
    """One function's part of a pseudocode or disassembly file."""
    for text in parts_of(path):
        i = text.find(f"{mark} {va}  ")
        if i >= 0:
            m = re.compile(rf"\n{re.escape(mark)} [0-9A-F]{{8,9}}  ").search(text, i + 1)
            return text[i:m.start() if m else len(text)]
    return ""


def group(row, link):
    src = row["source"] or link.get("source", "")
    if src:
        return safe(src)
    for r in read_tsv(PC / "map/publics.tsv"):
        if r["va"] == row["va"] and "f" in r["flags"]:
            if r["lib"]:
                return safe(f"_lib/{r['lib']}/{Path(r['obj']).stem}".lower())
            break  # publish.py only considers the first MAP function here
    return f"_unattributed/{row['va'][:-4]}0000"


def show_fn(what, x360):
    f = functions()
    primary, selected = {}, defaultdict(list)
    for l in symbols():
        va = l["va"]
        primary.setdefault(va, l)  # publish.py groups the PC body by the first match
        if l["ref_name"] == what:
            selected[va].append(l)
    if re.fullmatch(r"[0-9A-Fa-f]{8,9}", what):
        vas = [what.upper()]
    else:
        head = "?" + "@".join(reversed(what.split("::"))) + "@"
        vas = list(selected)
        vas += [va for va, r in f.items() if r["name"].startswith(head) and va not in selected]
    if not vas:
        sys.exit(f"no PC function {what}")
    for va in vas:
        if not selected[va] and va in primary:
            selected[va].append(primary[va])
    ref_vas = {l["ref_va"] for va in vas for l in selected[va]}
    params = {r["va"]: r["params"] for r in read_tsv(X360 / "pdb/params.tsv") if r["va"] in ref_vas}
    if x360:
        # Xbox 360 can fold a different set of functions at the reference address.
        sources = {r["va"]: r["source"] for r in read_tsv(X360 / "functions.tsv") if r["va"] in ref_vas}
    unpack()
    for va in vas:
        r = f.get(va)
        if not r:
            print(f"{va}: not a function start")
            continue
        g = group(r, primary.get(va, {}))
        refs = selected[va]
        print(f"=== {va}  {r['name']}")
        if not refs:
            print(f"    {r['source']}:{r['line']}  size {r['size']}")
        for l in refs:
            print(f"    {l['ref_name']}  {l['source']}:{l['line']}  size {r['size']}")
            print(f"    x360_release {l['ref_va']}  params: {params.get(l['ref_va'], '(not recorded)')}")
        print("--- pseudocode\n" + block(PC / "pseudocode" / f"{g}.c", "//", va))
        print("--- disassembly\n" + re.sub(r"(?m)^(  [0-9A-F]{9})  [0-9A-F]+ +", r"\1  ", block(DISASM / f"{g}.asm", ";", va)))
        if not x360:
            continue
        for l in refs:
            for build in ("x360_release", "x360_master"):
                src = ROOT / "analysis" / build / "pseudocode"
                if build == "x360_release" and src.exists():
                    source = sources.get(l["ref_va"], l["source"]) or f"_unattributed/{l['ref_va'][:-4]}0000"
                    text = block(src / f"{safe(source)}.c", "//", l["ref_va"])
                else:
                    text = ""
                    path = src / f"{safe(l['source'])}.c"
                    if path.exists():
                        for b in re.split(r"\n(?=// [0-9A-F]{8}  )", path.read_text(errors="replace")):
                            if re.match(rf"// [0-9A-F]{{8}}  {re.escape(l['ref_name'])}  ", b):
                                text += b
                if text:
                    print(f"--- {build}\n{text}")
                    break


def main():
    args = [a for a in sys.argv[1:] if a != "--x360"]
    if len(args) < 2:
        sys.exit(__doc__)
    cmd, what = args[0], args[1:]
    if cmd == "file":
        f = functions()
        by_source = defaultdict(list)
        for l in symbols():
            if l["source"] in what:
                by_source[l["source"]].append((int(l["line"] or 0), l["va"], l))
        calls = defaultdict(set)
        for r in read_tsv(PC / "ghidra/callgraph.tsv"):
            calls[r["caller"]].add(r["callee"])
        for src in what:
            rows = by_source[src]
            have = {l["ref_va"] for _, _, l in rows}
            print(f"== {src}: {len(rows)} functions in the PC prototype")
            for line, va, l in sorted(rows, key=lambda r: r[:2]):
                out = [f[c]["name"][:60] for c in sorted(calls[va]) if c != va and c in f]
                print(f"{line:>5}  {va}  x360 {l['ref_va']}  {f[va]['size'] if va in f else '?':>5} B  {l['ref_name']}"
                      f"  ->  {', '.join(out[:6])}{' ...' if len(out) > 6 else ''}")
            for r in read_tsv(X360 / "pdb/functions.tsv"):
                if r["source"] == src and r["va"] not in have and r["line"]:
                    print(f"{r['line']:>5}  (Xbox 360 only)  x360 {r['va']}  {r['size']:>5} B  {r['name']}")
    elif cmd == "fn":
        for w in what:
            show_fn(w, "--x360" in sys.argv)
    elif cmd == "find":
        f = functions()
        for va, r in f.items():
            if any(w.lower() in (r["name"] + " " + r["source"]).lower() for w in what):
                print(va, r["size"], r["name"][:170], r["source"], r["line"])
    elif cmd == "type":
        for w in what:
            pat = re.compile(rf"(?m)^(?:class|struct|union|enum) {re.escape(w)}(?: |$)[^\n]*\{{.*?^\}};", re.S)
            n = 0
            for p in sorted((X360 / "pdb/types").glob("*.h")):
                for m in pat.finditer(p.read_text()):
                    print(m[0] + "\n")
                    n += 1
            if not n:
                print(f"no definition of {w}")
    elif cmd == "sym":
        for r in read_tsv(PC / "map/publics.tsv"):
            if any(w.upper() == r["va"] or w in r["name"] for w in what):
                print(r["va"], r["name"][:240], r["flags"])
    elif cmd == "vtable":
        import pefile
        pe = pefile.PE(str(ROOT / "originals/pc_proto.exe"), fast_load=True)
        base = pe.OPTIONAL_HEADER.ImageBase
        at, starts = {}, {}
        for r in read_tsv(PC / "map/publics.tsv"):
            at.setdefault(int(r["va"], 16), []).append((r["name"], "f" in r["flags"]))
            if r["name"].startswith(tuple("??_7" + "@".join(reversed(w.split("::"))) + "@@" for w in what)):
                starts[int(r["va"], 16)] = r["name"]
        for va, name in sorted(starts.items()):
            print(f"{va:09X}  {name}")
            for i in range(2000):
                target = struct.unpack("<Q", pe.get_data(va + 8 * i - base, 8))[0]
                names = [n for n, f in at.get(target, []) if f]
                if not names or i and va + 8 * i in starts:
                    break
                print(f"  +{8 * i:03X}  {target:09X}  " + " | ".join(names[:3])[:200] + (" ..." if len(names) > 3 else ""))
    elif cmd == "callers":
        f = functions()
        want = {w.upper() for w in what}
        for va in sorted({r["caller"] for r in read_tsv(PC / "ghidra/callgraph.tsv") if r["callee"] in want}):
            print(va, f.get(va, {}).get("name", "")[:150], f.get(va, {}).get("source", ""))
    elif cmd == "data":
        import pefile
        va, n = int(what[0], 16), int(what[1]) if len(what) > 1 else 64
        pe = pefile.PE(str(ROOT / "originals/pc_proto.exe"), fast_load=True)
        raw = pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, n)
        for i in range(0, len(raw), 16):
            b = raw[i:i + 16]
            fl = " ".join(f"{x:.9g}" for x in struct.unpack(f"<{len(b) // 4}f", b[:len(b) // 4 * 4]))
            print(f"{va + i:09X}  {b.hex(' ', 4):<36} {fl:<50} {''.join(chr(c) if 32 <= c < 127 else '.' for c in b)}")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
