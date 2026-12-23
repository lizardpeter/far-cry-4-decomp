#!/usr/bin/env python3
"""Extract structured tables from an original PDB and/or linker MAP into analysis/<build>/. Generated output only;
the same inputs give identical files.

    python3 tools/pdb/extract.py <build-id> <exe> <pdb|-> <map|->      `-`: the build has no such file

Needs llvm-pdbutil (apt install llvm) and resymc built from resym 5be09381 with tools/pdb/resym-*.patch (see
.github/workflows/ghidra.yml). The PDB is repacked first (tools/pdb/repack.py). The text dumps are read as streams:
the Release build's symbol dump alone is over 1 GB, so the dumps are never stored.
Tables over 45 MB are split into <name>.part-NN.tsv (tools/tables.py).

Writes under analysis/<build>/:
  pdb/sections.tsv    section index, name, address, virtual size
  pdb/modules.tsv     one row per compiland: index, obj, lib
  pdb/functions.tsv   every procedure: va, size, name, scope, module, source, line, type, symbol (decorated name)
  pdb/params.tsv      va, then the parameters in order as `name: type`, joined with ` | `
  pdb/statics.tsv     file- and function-static data: source, scope, name, va, type
  pdb/data.tsv        public data symbols: va, decorated name (string literals `??_C@` left out: they are in the exe)
  pdb/sources.txt     every original source file the line tables name
  pdb/types/          every type as C++ with offsets and sizes (resymc), sorted, in files under 45 MB:
                      game-*.h (no template arguments in the name), templates-*.h, forward.h, errors.txt
  map/publics.tsv     linker MAP symbols: va, name, flags, lib, obj (unwind, handler and string-literal rows left out)

Sources: this is a unity build, so a module (Unity7.obj) says nothing about a function's file. `source` is the file of
the function's own first line block; a function without line data has none. Identical code folding leaves one line
entry for several functions: a folded function whose class has no other code in that file gets its class's most common
file instead, without a line, or none.
"""
import hashlib
import re
import struct
import subprocess
import sys
import tempfile
import tomllib
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from repack import repack  # noqa: E402
from tables import write_tsv as tsv  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SRC_PREFIXES = [r.lower().rstrip("\\") + "\\" for r in
                tomllib.loads((ROOT / "target.toml").read_text()).get("source_roots", [])]
PART = 45 << 20


def image_base(exe):
    with open(exe, "rb") as f:
        d = f.read(0x1000)
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    if struct.unpack_from("<H", d, pe + 24)[0] == 0x20B:
        return struct.unpack_from("<Q", d, pe + 48)[0]
    return struct.unpack_from("<I", d, pe + 52)[0]


def rel_source(path):
    """Original absolute path -> path in the source tree. The compiler wrote paths in lower case already."""
    low = path.lower()
    for pre in SRC_PREFIXES:
        if low.startswith(pre):
            return low[len(pre):].replace("\\", "/")
    return "<external>/" + re.sub(r"^[a-z]:\\", "", low).replace("\\", "/")


def dump(pdb, *args):
    """llvm-pdbutil's output line by line."""
    p = subprocess.Popen(["llvm-pdbutil", "dump", *args, str(pdb)], stdout=subprocess.PIPE, text=True,
                         encoding="utf-8", errors="replace", bufsize=1 << 20)
    for line in p.stdout:
        yield line.rstrip("\n")
    if p.wait():
        sys.exit(f"llvm-pdbutil dump {' '.join(args)} failed ({p.returncode})")


def read_sections(pdb):
    secs = []
    for line in dump(pdb, "-section-headers"):
        if m := re.match(r"\s*SECTION HEADER #(\d+)", line):
            secs.append({"index": int(m[1]), "name": ""})
        elif secs and (m := re.match(r"\s*(\S+) (name|virtual size|virtual address)$", line)):
            secs[-1][m[2]] = m[1] if m[2] == "name" else int(m[1], 16)
    return secs


BASIC = {0x03: "void", 0x08: "HRESULT", 0x10: "signed char", 0x11: "short", 0x12: "long", 0x13: "__int64",
         0x20: "unsigned char", 0x21: "unsigned short", 0x22: "unsigned long", 0x23: "unsigned __int64",
         0x30: "bool", 0x40: "float", 0x41: "double", 0x70: "char", 0x71: "wchar_t", 0x72: "short",
         0x73: "unsigned short", 0x74: "int", 0x75: "unsigned int", 0x76: "__int64", 0x77: "unsigned __int64"}


class Types:
    """Full names for type indices (the symbol dump cuts names at 32 characters)."""
    HEAD = re.compile(r"\s*0x([0-9A-F]+) \| (LF_\w+) \[size = \d+\](?: `(.*)`)?")
    REF = re.compile(r"(?:referent|element type|Type) ?[:=] ?0x([0-9A-F]+)")

    def __init__(self, pdb):
        self.rec, cur = {}, None
        for line in dump(pdb, "-types"):
            if "| LF_" in line and (m := self.HEAD.match(line)):
                ti, leaf, name = int(m[1], 16), m[2], m[3]
                cur = None
                if leaf in ("LF_POINTER", "LF_MODIFIER", "LF_ARRAY"):
                    cur = self.rec[ti] = [leaf, 0, ""]
                elif leaf in ("LF_CLASS", "LF_STRUCTURE", "LF_UNION", "LF_ENUM", "LF_INTERFACE"):
                    self.rec[ti] = name
                elif leaf in ("LF_PROCEDURE", "LF_MFUNCTION"):
                    self.rec[ti] = "<function>"
            elif cur is not None:
                if m := self.REF.search(line):
                    cur[1] = int(m[1], 16)
                if cur[0] == "LF_POINTER" and "mode = " in line:
                    cur[2] = ("&&" if "mode = rvalue ref" in line else "&" if "mode = ref" in line else "*") + (
                        " const" if re.search(r"opts = [^,\[]*const", line) else "")
                elif cur[0] == "LF_MODIFIER" and "modifiers = " in line:
                    cur[2] = line.split("modifiers = ")[1].strip()
                elif cur[0] == "LF_ARRAY" and (m := re.search(r"size: (\d+)", line)):
                    cur[2] = m[1]

    def name(self, ti, depth=0):
        if ti < 0x1000:
            return BASIC.get(ti & 0xFF, f"T_{ti & 0xFF:02X}") + ("*" if ti & 0xF00 else "")
        r = self.rec.get(ti)
        if r is None or depth > 12:
            return f"T_{ti:X}"
        if isinstance(r, str):
            return r
        inner = self.name(r[1], depth + 1)
        if r[0] == "LF_POINTER":
            return inner + (r[2] or "*")
        if r[0] == "LF_MODIFIER":
            return f"{r[2]} {inner}"
        return f"{inner}[{r[2]} bytes]"


def read_symbols(pdb, types, va_of):
    """(procs, params, statics). A procedure's records run to its S_END (`end` offset)."""
    head = re.compile(r"\s*(\d+) \| (S_\w+) \[size = \d+\] `(.*)`(?: \(addr.*)?\s*$")
    want = {"S_GPROC32", "S_LPROC32", "S_THUNK32", "S_LDATA32", "S_LTHREAD32", "S_LOCAL", "S_REGREL32", "S_REGISTER"}
    procs, params, statics = [], {}, []
    mod, proc, end, inline, pend = None, None, -1, 0, None
    detail = []

    def finish():
        nonlocal proc, end
        rec, kind, name = pend
        text = " ".join(detail)
        if kind in ("S_GPROC32", "S_LPROC32", "S_THUNK32"):
            a = re.search(r"addr = (\d{4}):(\d+)", text)
            if not a or int(a[1]) == 0:
                proc = None
                return
            size = re.search(r"(?:code size|len) = (\d+)", text)
            ty = re.search(r"type = `0x[0-9A-F]+ \((.*)\)`", text)
            proc = va_of(int(a[1]), int(a[2]))
            e = re.search(r"end = (\d+)", text)
            end = int(e[1]) if e else -1
            scope = {"S_GPROC32": "global", "S_LPROC32": "local", "S_THUNK32": "thunk"}[kind]
            procs.append([proc, int(size[1]) if size else "", name, scope, mod, ty[1] if ty else ""])
        elif kind in ("S_LDATA32", "S_LTHREAD32"):
            a = re.search(r"addr = (\d{4}):(\d+)", text)
            t = re.search(r"type = 0x([0-9A-F]+)", text)
            if a and int(a[1]):
                statics.append([proc if rec < end else None, procs[-1][2] if rec < end and procs else "", name,
                                va_of(int(a[1]), int(a[2])), types.name(int(t[1], 16)) if t else ""])
        elif proc and rec < end and not inline and kind == "S_LOCAL" and re.search(r"flags = [^,]*param", text):
            t = re.search(r"type ?= ?0x([0-9A-F]+)", text)
            params.setdefault(proc, []).append((name, types.name(int(t[1], 16)) if t else "?"))

    for line in dump(pdb, "-symbols"):
        if " | S_" in line:
            if pend:
                finish()
                pend = None
            if "| S_INLINESITE_END" in line:
                inline -= 1
            elif "| S_INLINESITE " in line:
                inline += 1
            elif (m := head.match(line)) and m[2] in want:
                pend, detail = (int(m[1]), m[2], m[3]), []
                if m[2] in ("S_GPROC32", "S_LPROC32"):
                    inline = 0
        elif pend:
            if line.startswith("Mod ") or line.lstrip().startswith("Mod "):
                finish()
                pend = None
            elif len(detail) < 3:
                detail.append(line)
        if "Mod " in line and (m := re.match(r"\s*Mod (\d{4,}) \|", line)):
            mod, proc, end, inline = int(m[1]), None, -1, 0
    if pend:
        finish()
    return procs, params, statics


def read_lines(pdb, va_of):
    """Function start -> (source, first line)."""
    out, src, pending = {}, "", None
    files = set()
    fhead = re.compile(r"^\s*(\S.*) \((?:(?:MD5|SHA-?1|SHA-?256|SHA_256): [0-9A-Fa-f]+|no checksum)\)$")
    block = re.compile(r"\s*(\d{4}):([0-9A-F]{8})-[0-9A-F]{8}, line/addr entries")
    for line in dump(pdb, "-l"):
        if re.match(r"\s*Mod \d{4,} \|", line):
            src, pending = "", None
        elif m := fhead.match(line):
            src = rel_source(m[1])
            files.add(src)
        elif m := block.match(line):
            pending = va_of(int(m[1]), int(m[2], 16))
        elif pending is not None and (m := re.match(r"\s*(\d+) [0-9A-F]{8}", line)):
            out.setdefault(pending, (src, int(m[1])))
            pending = None
    return out, files


def owner(name):
    """The qualifier of a function name: everything before the last `::` outside template arguments."""
    depth, i = 0, len(name)
    while i > 1:
        i -= 1
        if name[i] == ">" and name[i - 1] != "-":
            depth += 1
        elif name[i] == "<":
            depth -= 1
        elif depth <= 0 and name[i - 1:i + 1] == "::":
            return name[:i - 1]
    return ""


def read_publics(pdb, va_of):
    funcs, data, name = {}, [], None
    for line in dump(pdb, "-publics"):
        if "| S_PUB32 " in line:
            m = re.search(r"`(.*)`", line)
            name = m[1] if m else None
        elif name and (m := re.search(r"flags = (.*), addr = (\d{4}):(\d+)", line)):
            if int(m[2]):
                va = va_of(int(m[2]), int(m[3]))
                if "function" in m[1]:
                    funcs.setdefault(va, []).append(name)
                elif not name.startswith("??_C@"):
                    data.append((va, name))
            name = None
    return funcs, sorted(data)


def write_types(out, pdb):
    d = out / "pdb" / "types"
    d.mkdir(parents=True, exist_ok=True)
    for old in d.iterdir():
        old.unlink()
    with tempfile.TemporaryDirectory() as t:
        res = subprocess.run(["resymc", "dump-all", "-s", "-x", "-f", "portable", str(pdb), f"{t}/types.h"],
                             capture_output=True, text=True)
        if res.returncode:
            sys.exit(f"resymc failed: {res.stderr[-2000:]}")
        chunks = Path(t, "types.h").read_text(errors="replace").split("\n\n")
    # resymc writes in hash order, different on every run: sort, one definition per block
    decl = re.compile(r"(struct|union|enum|class) [^{]+;")
    fwd, game, templ = set(), set(), set()
    for c in chunks:
        body = []
        for line in c.strip("\n").split("\n"):
            (fwd.add if decl.fullmatch(line) else body.append)(line)
        if not any(body):
            continue
        first = next((l for l in body if re.match(r"(struct|union|enum|class) ", l)), "")
        name = re.split(r" [:{] ", first.split(" ", 1)[-1] if first else "")[0]
        (templ if "<" in name else game).add("\n".join(body))
    (d / "forward.h").write_text("\n".join(sorted(fwd)) + "\n")
    note = "// GENERATED by tools/pdb/extract.py from the original PDB. Do not edit.\n\n"
    for kind, defs in (("game", game), ("templates", templ)):
        part, size, n = [], 0, 0

        def flush():
            nonlocal part, size, n
            if part:
                (d / f"{kind}-{n:02d}.h").write_text(note + "\n\n".join(part) + "\n")
                part, size, n = [], 0, n + 1
        for t in sorted(defs):
            if size + len(t) > PART:
                flush()
            part.append(t)
            size += len(t) + 2
        flush()
    errors = sorted({l.split("] ", 1)[-1] for l in res.stderr.splitlines() if "ERROR" in l})
    (d / "errors.txt").write_text("".join(e + "\n" for e in errors))
    print(f"{out.name}: {len(game):,} types, {len(templ):,} template instances, {len(errors)} not rebuilt")


def extract_pdb(out, pdb, base):
    secs = read_sections(pdb)
    rva = {s["index"]: s["virtual address"] for s in secs}

    def va_of(seg, off):
        return f"{base + rva[seg] + off:08X}"
    tsv(out / "pdb" / "sections.tsv", ["index", "name", "va", "vsize"],
        [[s["index"], s["name"], f"{base + s['virtual address']:08X}", f"{s['virtual size']:X}"] for s in secs])
    mods, cur = [], None
    for line in dump(pdb, "-modules"):
        if m := re.match(r"\s*Mod (\d{4,}) \| `(.*)`:", line):
            cur = [int(m[1]), rel_source(m[2]), ""]
            mods.append(cur)
        elif cur and (m := re.match(r"\s*Obj: `(.*)`:", line)):
            lib = rel_source(m[1])
            cur[2] = lib if lib != cur[1] else ""
    tsv(out / "pdb" / "modules.tsv", ["module", "obj", "lib"], mods)

    lines, files = read_lines(pdb, va_of)
    funcs, data = read_publics(pdb, va_of)
    types = Types(pdb)
    procs, params, statics = read_symbols(pdb, types, va_of)
    del types
    # identical code folding gives one address several names; the decorated name belongs to the row whose qualified
    # name it spells, else (one procedure at the address) to that row
    at = Counter(p[0] for p in procs)
    names = {}
    todo = sorted({s for v in funcs.values() for s in v})
    res = subprocess.run(["llvm-undname", "--no-calling-convention", "--no-return-type", "--no-access-specifier",
                          "--no-member-type", "--no-variable-type"], input="\n".join(todo) + "\n",
                         capture_output=True, text=True).stdout
    lines_ = res.split("\n")
    i = 0
    known = set(todo)
    while i < len(lines_) - 1:
        if lines_[i] in known:
            names[lines_[i]] = lines_[i + 1]
            i += 2
        else:
            i += 1

    plains = {}
    tags = re.compile(r"\b(?:class|struct|union|enum) |[ \s]")

    def plain(name):
        """One spelling for llvm-undname's and the PDB's names: no tag keywords, no spaces."""
        return tags.sub("", name)

    def symbol_of(va, name):
        syms = sorted(funcs.get(va, ()))
        if not syms:
            return ""
        key = plain(name)
        for s in syms:
            if s not in plains:
                plains[s] = plain(names.get(s, s))
            if plains[s].startswith(key + "(") or s.lstrip("_") == name.lstrip("_"):
                return s
        return syms[0] if len(syms) == 1 and at[va] == 1 else ""
    # ... and one line-table entry, the kept copy's: trust it only for names whose class has other, unfolded functions
    # in that file; otherwise take the class's own most common file, without a line
    home = {}
    for p in procs:
        if at[p[0]] == 1 and p[0] in lines and "::" in p[2]:
            home.setdefault(owner(p[2]), Counter())[lines[p[0]][0]] += 1

    def source_of(va, name):
        src, ln = lines.get(va, ("", ""))
        files_ = home.get(owner(name))
        if at[va] == 1 or not src or (files_ and src in files_):
            return src, ln
        return (min(files_, key=lambda f: (-files_[f], f)), "") if files_ else ("", "")
    seen, rows = set(), []
    for va, size, name, scope, mod, ty in sorted(procs, key=lambda r: (r[0], r[2], r[4] or 0)):
        if (va, name) in seen:
            continue
        seen.add((va, name))
        src, ln = source_of(va, name)
        rows.append([va, size, name, scope, mod, src, ln, ty, symbol_of(va, name)])
    have = {r[0] for r in rows}
    for va in sorted(set(funcs) - have):  # code with a public name and no procedure record (assembly, SDK objects)
        rows.append([va, "", names.get(funcs[va][0], funcs[va][0]), "public", "", *lines.get(va, ("", "")), "",
                     sorted(funcs[va])[0]])
    rows.sort(key=lambda r: (r[0], r[2]))
    tsv(out / "pdb" / "functions.tsv",
        ["va", "size", "name", "scope", "module", "source", "line", "type", "symbol"], rows)
    tsv(out / "pdb" / "params.tsv", ["va", "params"],
        [[va, " | ".join(f"{n}: {t}" for n, t in p)] for va, p in sorted(params.items())])
    tsv(out / "pdb" / "statics.tsv", ["source", "scope", "name", "va", "type"],
        sorted({(lines.get(p, ("", ""))[0] if p else "", s, n, va, t) for p, s, n, va, t in statics}))
    tsv(out / "pdb" / "data.tsv", ["va", "symbol"], data)
    (out / "pdb" / "sources.txt").write_text("".join(f + "\n" for f in sorted(files)))
    src = sum(1 for r in rows if r[5])
    print(f"{out.name}: {len(mods):,} modules, {len(rows):,} functions ({len({r[0] for r in rows}):,} addresses), "
          f"{src:,} with source, {sum(1 for r in rows if r[8]):,} with a decorated name, {len(params):,} with "
          f"parameters, {len(files):,} source files")


MAP_ROW = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8}|[0-9a-f]{16})((?: [fi])*)\s+(\S.*)$")
MAP_SKIP = ("$unwind$", "$pdata$", "$chain$", "$cppxdata$", "$stateUnwindMap$", "$tryMap$", "$handlerMap$",
            "$ip2state$", "??_C@", "__unwindfunclet$", "__catch$")


def extract_map(out, path):
    rows = []
    with open(path, errors="replace") as f:
        for line in f:
            m = MAP_ROW.match(line.rstrip())
            if not m or int(m[4], 16) == 0 or m[3].startswith(MAP_SKIP):
                continue
            lib, _, obj = m[6].strip().rpartition(":")
            rows.append((f"{int(m[4], 16):08X}", m[3], m[5].replace(" ", ""), lib, obj))
    tsv(out / "map" / "publics.tsv", ["va", "name", "flags", "lib", "obj"], sorted(set(rows)))
    fn = {r[0] for r in rows if "f" in r[2]}
    print(f"{out.name}: {len(rows):,} MAP symbols, {len(fn):,} function addresses")


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    build, exe, pdb, mapf = sys.argv[1:]
    out = ROOT / "analysis" / build
    inputs = [("exe", exe), ("pdb", pdb), ("map", mapf)]
    if pdb != "-":
        with tempfile.TemporaryDirectory() as t:
            work = Path(t) / "work.pdb"
            repack(pdb, work)
            write_types(out, work)
            extract_pdb(out, work, image_base(exe))
    if mapf != "-":
        extract_map(out, mapf)
    with open(out / "inputs.tsv", "w", newline="\n") as f:
        f.write("role\tsha256\n")
        for role, p in inputs:
            if p != "-":
                with open(p, "rb") as g:
                    f.write(f"{role}\t{hashlib.file_digest(g, 'sha256').hexdigest()}\n")


if __name__ == "__main__":
    main()
