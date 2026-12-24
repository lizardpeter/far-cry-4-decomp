"""src/ inside the enhanced DLL: which reconstructed functions can stand in for the original's in the running game.

Used by `tools/build_enhanced.py --with-src` (docs/enhanced-build.md, "The reconstruction in the running game").

A function goes live when it `matches` and can share the game's state. These can't, and calls of them from src/ are sent
to the original instead (`forwards`):

- one that uses a variable src/ defines and that can change: it would work on a copy of the game's
- one that installs a vtable: the object would point at the reconstruction's, which isn't complete
- one that enhanced/ replaces: the replacement has to win
- one that isn't `matches`
- one that calls a function of the first four kinds which the original has no address for

The open-source libraries (tools/external.py) aren't in it: the game keeps its own.
"""
import struct
import subprocess
import sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor

import external
from build_recon import CFLAGS, ROOT, compile_one, nm, run
from tables import read_tsv

EXTERNAL, CODE, WRITABLE = 2, 0x20, 0x80000000
OURS = "src$"  # a function of src/ that enhanced/ replaces, renamed so that both can be linked
CHANGES = "(changing data)"


def parse(path):
    """The symbols (name, section, storage class) and sections (flags, symbols used) of a COFF object."""
    d = path.read_bytes()
    machine, sections, _, table, count, _, _ = struct.unpack_from("<HHIIIHH", d)
    if machine != 0x8664:
        sys.exit(f"{path}: not an x64 COFF object")
    strings = table + count * 18

    def text(raw):
        if raw[:4] == bytes(4):
            raw = d[strings + struct.unpack("<I", raw[4:])[0]:].split(b"\0", 1)[0]
        return raw.rstrip(b"\0").decode()

    symbols, i = [], 0
    while i < count:
        raw = d[table + i * 18:table + i * 18 + 18]
        section, storage, aux = struct.unpack("<hxxBB", raw[12:])
        symbols += [(text(raw[:8]), section, storage)] + [None] * aux
        i += 1 + aux
    used = []
    for k in range(sections):
        h = d[20 + k * 40:60 + k * 40]
        at, = struct.unpack_from("<I", h, 24)
        n, = struct.unpack_from("<H", h, 32)
        flags, = struct.unpack_from("<I", h, 36)
        first = 0
        if n == 0xFFFF and flags & 0x01000000:  # more than fit the field: the first entry holds the count
            n, first = struct.unpack_from("<I", d, at)[0], 1
        used.append((flags, [struct.unpack_from("<I", d, at + 10 * j + 4)[0] for j in range(first, n)]))
    return symbols, used


def references(objects):
    """{function: symbols it uses}, {function: source}, {variable that can change}"""
    uses, where, changing = defaultdict(set), {}, set()
    for src, obj in objects:
        symbols, sections = parse(obj)
        functions = {}
        for s in symbols:
            if s and s[1] > 0 and s[2] == EXTERNAL:
                flags = sections[s[1] - 1][0]
                if flags & CODE:
                    functions[s[1]] = s[0]
                    where.setdefault(s[0], src)
                elif flags & WRITABLE:
                    changing.add(s[0])

        def reach(section, seen):  # through the tables and strings only this file knows
            out = set()
            for j in sections[section - 1][1]:
                name, target, storage = symbols[j]
                if storage == EXTERNAL:
                    out.add(name)
                elif target > 0 and target not in seen:
                    seen.add(target)
                    out |= {CHANGES} if sections[target - 1][0] & WRITABLE else reach(target, seen)
            return out

        for section, name in functions.items():
            uses[name] |= reach(section, {section})
    return uses, where, changing


class LiveSrc:
    """objs, defined ({name: source}), undefined, live ({name: source}), forwards ([(name, address)]), left_out."""

    def __init__(self, build, out, enhanced, vulkan, symbols):
        def address(name):
            vas = {r["va"] for r in symbols.get(name.removeprefix(OURS), [])}
            return int(vas.pop(), 16) if len(vas) == 1 else None

        # A section for each function, and no inlining, so that what a function uses can be told and changed
        CFLAGS.extend(["-ffunction-sections", "-fno-inline"])
        CFLAGS.remove("-DFC4_ENHANCED")
        folder = out / "src"
        folder.mkdir(parents=True, exist_ok=True)
        sources = sorted(p for p in (ROOT / "src").rglob("*.cpp") if not external.owns(p))
        jobs = [(s, folder / ("_".join(s.relative_to(ROOT).with_suffix("").parts) + ".obj")) for s in sources]
        with ThreadPoolExecutor(2) as pool:
            if not all(list(pool.map(compile_one, jobs))):
                sys.exit(1)
        objects = []
        for src, obj in jobs:
            both = [n for n, k in nm(obj, "--defined-only") if n in enhanced and n in symbols]
            linked = obj.with_suffix(".linked.obj")
            run("llvm-objcopy", *[a for n in both for a in ("--redefine-sym", f"{n}={OURS}{n}")], obj, linked)
            objects.append((str(src.relative_to(ROOT)), linked))
        self.objs = [o for _, o in objects]
        self.defined = {n for o in self.objs for n, _ in nm(o, "--defined-only")}
        self.undefined = {n for o in self.objs for n, _ in nm(o, "--undefined-only")}

        uses, where, changing = references(objects)
        matches = {int(r["va"], 16) for r in read_tsv(ROOT / "records" / "functions.tsv")
                   if r["build"] == build and r["status"] == "matches"}
        why = {}
        for name, used in uses.items():
            if name.startswith(OURS) or name in vulkan:
                why[name] = "replaced by enhanced/"
            elif CHANGES in used or used & changing:
                why[name] = "uses a variable of src/"
            elif any(u.startswith("??_7") for u in used):
                why[name] = "installs a vtable"
            elif address(name) is not None and address(name) not in matches:
                why[name] = "not `matches`"
        while more := {n for n in uses if n not in why and any(u in why and address(u) is None for u in uses[n])}:
            why.update(dict.fromkeys(more, "calls one that is left out"))
        self.left_out = Counter(why.values())
        self.forwards = [(n, address(n)) for n in sorted(why) if address(n) is not None]
        self.live = {n: where[n] for n in sorted(uses) if n not in why and address(n) in matches}
