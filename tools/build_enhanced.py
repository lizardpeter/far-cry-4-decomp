#!/usr/bin/env python3
"""Build the enhanced DLL: enhanced/ as a drop-in XINPUT9_1_0.dll for one original build (docs/enhanced-build.md).

    python3 tools/build_enhanced.py [--build pc_proto] [--originals originals] [--with-src]

Needs clang 18, lld and llvm. Writes build/<build>/enhanced/:

    XINPUT9_1_0.dll    goes next to the game's exe
    redirects.tsv      every function it replaces
    symbols.tsv        where the replacements are in the DLL, for tests/enhanced

A function under enhanced/ with an original function's decorated name replaces it. Whatever enhanced/ uses and doesn't
define is the original's: functions and globals by their address in the MAP, through slots that the DLL moves to where
Windows loaded FC64.dll; imports by linking against the same DLLs. src/ isn't in the DLL, because the game already has
that code. --with-src puts it in all the same, to try the reconstruction in the running game (tools/live_src.py): the
output goes to build/<build>/live/, and what can't be replaced there is left to the original instead of stopping the build.

A function named vulkan$<decorated name> replaces it only when the game draws with Vulkan (the renderer setting); these
are in vulkan_redirects.tsv, and enhanced/vulkan is where they come from (docs/vulkan.md).

The build stops when a replacement is unsafe or undocumented: an address shared with other functions (the linker folded
them, so all would be replaced), a function too short for the 5-byte jump, a branch into those 5 bytes, or a function
that records/patches.tsv doesn't list (or lists without a replacement).
"""
import argparse
import hashlib
import re
import subprocess
import sys
import tomllib
from bisect import bisect_right
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import capstone
import pefile

from external import FLAGS as EXTERNAL_FLAGS
from build_recon import CFLAGS, ROOT, check_prototypes, compile_one, nm, run
from live_src import LiveSrc
from tables import read_tsv, write_tsv

RUNTIME = {"DllMain", "XInputGetState", "XInputSetState", "XInputGetCapabilities", "XInputGetDSoundAudioDeviceGuids"}
JUMP = 5
VULKAN = "vulkan$"


def stolen(md, code, va):
    """How many bytes of whole instructions the jump overwrites, or 0 if they depend on where they are."""
    n = 0
    for ins in md.disasm(code[:32], va):
        if ins.group(capstone.CS_GRP_JUMP) or ins.group(capstone.CS_GRP_CALL) or ins.group(capstone.CS_GRP_RET) \
                or "rip" in ins.op_str:
            return 0
        n += ins.size
        if n >= JUMP:
            return n
    return 0


def external_objects(out):
    """The libraries of others that only the enhanced build has: enhanced/external/*/build.toml, as in tools/external.py.
    Returns their objects and the names they define."""
    objs, names = [], set()
    for toml in sorted((ROOT / "enhanced" / "external").glob("*/build.toml")):
        lib = tomllib.loads(toml.read_text())
        flags = [f.replace("$HERE", str(toml.parent)) for f in lib["flags"]]
        cmd = ["clang", *(f for f in EXTERNAL_FLAGS if not f.startswith("-O")), *flags]
        jobs = []
        for source in lib["sources"]:
            obj = out / "obj" / f"external_{toml.parent.name}_{source.replace('/', '_')}.obj"
            objs.append(obj)
            new = max(toml.stat().st_mtime, Path(__file__).stat().st_mtime, (toml.parent / source).stat().st_mtime)
            if not obj.exists() or obj.stat().st_mtime <= new:
                jobs.append([*cmd, "-c", toml.parent / source, "-o", obj])
        with ThreadPoolExecutor() as pool:
            list(pool.map(lambda c: run(*c), jobs))
    for obj in objs:
        names |= {n for n, kind in nm(obj, "--defined-only") if kind in "TDRBC" and not n.startswith((".", "__real@", "__xmm@", "@feat"))}
    return objs, names


def quote(name):
    return '"' + name + '"'


def stand_in(pe, name, out):
    """A DLL in the place of one that enhanced/ does without: Windows wants all of the game's imports to be there before it
    lets any code run. Every function does nothing and returns 0."""
    names = next([i.name.decode() for i in d.imports] for d in pe.DIRECTORY_ENTRY_IMPORT if d.dll.decode().lower() == name)
    asm, obj = out / f"{name}.s", out / f"{name}.obj"
    asm.write_text("".join(f"\t.globl {n}\n{n}:\n\txorl %eax, %eax\n\tret\n" for n in names))
    run("clang", "--target=x86_64-pc-windows-msvc", "-c", asm, "-o", obj)
    run("lld-link", "/dll", "/noentry", "/nodefaultlib", "/dynamicbase", "/highentropyva", "/Brepro", f"/out:{out / name}",
        *(f"/export:{n}" for n in names), obj)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="pc_proto")
    ap.add_argument("--originals", default=str(ROOT / "originals"))
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--emulator", action="store_true", help="test-only DLL for Unicorn, never installed")
    mode.add_argument("--with-src", action="store_true", help="also replace what src/ has reconstructed")
    opt = ap.parse_args()
    spec = next(b for b in tomllib.loads((ROOT / "target.toml").read_text())["build"] if b["id"] == opt.build)
    exe = Path(opt.originals) / f"{opt.build}.exe"
    if hashlib.sha256(exe.read_bytes()).hexdigest() != spec["exe"]["sha256"]:
        sys.exit(f"{exe} is not the original in target.toml")
    pe = pefile.PE(str(exe), fast_load=True)
    pe.parse_data_directories([1])
    base = pe.OPTIONAL_HEADER.ImageBase
    out = ROOT / "build" / opt.build / ("live" if opt.with_src else "enhanced")
    if opt.emulator:
        out = out.with_name("enhanced-emulator")
        CFLAGS.append("-DFC4_SIMD_EMULATOR")
    (out / "obj").mkdir(parents=True, exist_ok=True)

    symbols, at = defaultdict(list), defaultdict(list)
    for r in read_tsv(ROOT / "analysis" / opt.build / "map" / "publics.tsv"):
        symbols[r["name"]].append(r)
        if "f" in r["flags"]:
            at[int(r["va"], 16)].append(r["name"])
    starts = sorted(at)

    CFLAGS.extend([f"-I{ROOT / 'enhanced'}", "-DFC4_ENHANCED"])
    objs, defined, undefined = [], {}, set()
    for src in sorted((ROOT / "enhanced").rglob("*.cpp")):
        obj = out / "obj" / ("_".join(src.relative_to(ROOT / "enhanced").with_suffix("").parts) + ".obj")
        if not compile_one((src, obj)):
            sys.exit(1)
        objs.append(obj)
        sections = subprocess.run(["llvm-readobj", "--sections", str(obj)], capture_output=True, text=True).stdout
        if ".CRT$X" in sections:
            sys.exit(f"{src.relative_to(ROOT)}: a global needs a constructor at start-up, which nothing would run")
        for name, kind in nm(obj, "--defined-only"):
            if kind in "TDRB" and not name.startswith((".", "__real@", "__xmm@", "??_C@", "@feat")):
                defined.setdefault(name, ("function" if kind == "T" else "data", str(src.relative_to(ROOT))))
        undefined |= {n for n, _ in nm(obj, "--undefined-only")}
    check_prototypes(defined, symbols)
    libraries, provided = external_objects(out)
    if clash := sorted(provided & (set(symbols) | set(defined))):
        sys.exit(f"enhanced/external: also names of the original or of enhanced/: {clash}")
    live = LiveSrc(opt.build, out, set(defined), {n.removeprefix(VULKAN) for n in defined if n.startswith(VULKAN)},
                   symbols) if opt.with_src else None
    if live:
        objs += live.objs
        undefined |= live.undefined
        undefined -= live.defined
    objs += libraries
    undefined |= {n for o in libraries for n, _ in nm(o, "--undefined-only")}
    undefined -= set(defined) | provided | {"_fltused"}
    undefined = {n for n in undefined if not n.startswith("fc4_")}

    # --- what gets replaced
    patches = {}
    for r in read_tsv(ROOT / "records" / "patches.tsv"):
        for va in re.findall(r"\b[0-9A-F]{9}\b", r["functions"]):
            patches[int(va, 16)] = r["id"]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    wants_original = {n.removeprefix("__imp_").removeprefix("original$") for n in undefined if "original$" in n}
    redirects, errors, unreplaceable = [], [], 0
    replacements = defined | ({n: ("src", s) for n, s in live.live.items()} if live else {})
    for symbol, (kind, src) in sorted(replacements.items(), key=lambda d: (d[0].startswith(VULKAN), d[0])):
        name = symbol.removeprefix(VULKAN)  # those for Vulkan last: they win over a replacement for any renderer
        if symbol != name and name not in symbols:
            errors.append(f"{symbol} ({src}): the original has no such function")
        if kind == "data" or name not in symbols or name in RUNTIME:
            continue
        found = len(errors)
        va = int(symbols[name][0]["va"], 16)
        where = f"{name} ({va:09X}, {src})"
        if len(at[va]) > 1:
            errors.append(f"{where}: the linker folded it with {len(at[va]) - 1} others, e.g. "
                          f"{next(n for n in at[va] if n != name)}; replace its callers instead")
        end = starts[bisect_right(starts, va)]
        code = pe.get_data(va - base, end - va)
        body = list(md.disasm(code, va))
        size = next((i.address + i.size - va for i in reversed(body) if i.mnemonic not in ("int3", "nop")), 0)
        if size < JUMP:
            errors.append(f"{where}: {size} bytes, too short for the jump")
        for i in body:
            if i.group(capstone.CS_GRP_JUMP) and i.operands and i.operands[0].type == capstone.x86.X86_OP_IMM \
                    and va < i.operands[0].imm < va + JUMP:
                errors.append(f"{where}: {i.address:09X} branches into its first {JUMP} bytes")
        n = stolen(md, code, va)  # original$vulkan$<name> is the original of one for Vulkan
        if symbol in wants_original and (not n or (symbol != name and name in defined)):
            errors.append(f"{where}: its first instructions can't be moved, so its original can't be called")
        if kind == "src":  # the original keeps what can't be replaced
            unreplaceable += len(errors) > found
            if len(errors) > found:
                del errors[found:]
                continue
        elif va not in patches:
            errors.append(f"{where}: not in records/patches.tsv")
        # The runtime compares the 16 bytes at the address, so they are read from the image even when the function is
        # shorter (an import thunk is 6 bytes and is followed by the next one).
        first = pe.get_data(va - base, 16).ljust(16, b"\0")
        redirects.append((symbol, va, n if symbol in wants_original else 0, first,
                          src if kind == "src" else patches.get(va, "")))
    replaced = {r[1] for r in redirects}
    errors += [f"records/patches.tsv: {p} lists {va:09X}, which nothing replaces" for va, p in patches.items()
               if va not in replaced]
    errors += [f"original of {n} is used, but {n} isn't replaced" for n in wants_original - {r[0] for r in redirects}]

    # --- what enhanced/ takes from the original
    imports = {i.name.decode(): d.dll.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.name}
    imports |= {r["name"]: r["dll"] for r in read_tsv(ROOT / "enhanced" / "runtime" / "imports.tsv")}
    asm, moved, libs = ["\t.data", "\t.globl _fltused", "_fltused: .long 0"], [], defaultdict(set)
    originals = {}
    for name in sorted(undefined):
        plain = name.removeprefix("__imp_")
        if plain.startswith("original$"):
            originals[plain.removeprefix("original$")] = name
        elif plain in symbols and (name != plain or "f" in symbols[plain][0]["flags"]) and (
                plain not in imports or name not in symbols and any("f" not in r["flags"] for r in symbols[plain])):
            if len({r["va"] for r in symbols[plain]}) > 1:
                errors.append(f"{plain}: {len(symbols[plain])} addresses in the MAP")
            moved.append((name, name != plain, symbols[plain][0]["va"]))
        elif plain in imports:
            libs[imports[plain]].add(plain)
        else:
            errors.append(f"{plain}: neither the original's nor in enhanced/runtime/imports.tsv")
    if errors:
        sys.exit("\n".join(errors))
    asm += ["\t.balign 8", "\t.globl fc4_slots_start, fc4_slots_end", "fc4_slots_start:"]
    for i, (name, direct, va) in enumerate(moved):
        asm += ([f"\t.globl {quote(name)}", f"{quote(name)}:"] if direct else [f"slot{i}:"]) + [f"\t.quad 0x{va}"]
    asm += ["fc4_slots_end:"]
    asm += [f"\t.globl {quote(s)}\n{quote(s)}: .quad 0" for s in originals.values()]
    asm += ["\t.section .rdata,\"dr\"", "\t.globl fc4_redirects, fc4_redirect_count, fc4_timestamp, fc4_image_size, "
            "fc4_preferred_base, fc4_forwards, fc4_forward_count", "\t.balign 8", f"fc4_preferred_base: .quad 0x{base:X}",
            f"fc4_redirect_count: .long {len(redirects)}", f"fc4_timestamp: .long 0x{pe.FILE_HEADER.TimeDateStamp:X}",
            f"fc4_image_size: .long 0x{pe.OPTIONAL_HEADER.SizeOfImage:X}",
            f"fc4_forward_count: .long {len(live.forwards) if live else 0}", "\t.balign 8", "fc4_forwards:"]
    asm += [f"\t.quad {quote(n)}, 0x{va - base:X}" for n, va in live.forwards] if live else []
    asm += ["fc4_redirects:"]
    for i, (name, va, n, first, patch) in enumerate(redirects):
        renderer = "1" if name.startswith(VULKAN) else "0xffffffff"
        asm += [f"\t.long 0x{va - base:X}, {n}", "\t.byte " + ", ".join(map(str, first)), f"\t.quad {quote(name)}",
                f"\t.quad {quote(originals[name]) if name in originals else 0}", f"\t.quad patch{i}, name{i}, {renderer}"]
    for i, (name, va, n, first, patch) in enumerate(redirects):
        asm += [f'patch{i}: .short {", ".join(str(ord(c)) for c in patch)}, 0', f'name{i}: .asciz "{patch} {name}"']
    asm += ["\t.text"] + [f"\t.globl {quote(n)}\n{quote(n)}: jmpq *slot{i}(%rip)"
                          for i, (n, direct, _) in enumerate(moved) if not direct]
    (out / "link.s").write_text("\n".join(asm) + "\n")
    run("clang", "--target=x86_64-pc-windows-msvc", "-c", out / "link.s", "-o", out / "link.obj")
    archives = []
    for dll, names in sorted(libs.items()):
        (out / f"{dll}.def").write_text(f"LIBRARY {dll}\nEXPORTS\n" + "".join(f"  {n}\n" for n in sorted(names)))
        run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / f"{dll}.def", "-l", out / f"{dll}.lib")
        archives.append(out / f"{dll}.lib")
    dll = out / "XINPUT9_1_0.dll"
    run("lld-link", "/dll", "/entry:DllMain", "/nodefaultlib", "/base:0x200000000", "/dynamicbase", "/highentropyva",
        "/opt:noref", "/Brepro", f"/map:{out / 'link.map'}", f"/out:{dll}", out / "link.obj", *objs, *archives)

    got = {e.name.decode() for e in pefile.PE(str(dll)).DIRECTORY_ENTRY_EXPORT.symbols}
    if got != RUNTIME - {"DllMain"}:
        sys.exit(f"{dll} exports {sorted(got)}")
    stand_in(pe, "bink2w64.dll", out)
    rows = re.findall(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s", (out / "link.map").read_text(), re.M)
    write_tsv(out / "symbols.tsv", ["name", "va"], [(n, f"{int(v, 16):09X}") for n, v in rows])
    for file, vulkan in ("redirects.tsv", False), ("vulkan_redirects.tsv", True):
        write_tsv(out / file, ["name", "va", "patch", "src", "stolen"],
                  [(n, f"{va:09X}", p, replacements[n][1], size) for n, va, size, _, p in redirects
                   if n.startswith(VULKAN) == vulkan])
    print(f"{opt.build}: {dll.relative_to(ROOT)}, {len(redirects)} functions replaced by {len(set(patches.values()))} "
          f"patches{' and src/' if live else ''}, {len(moved)} symbols taken from the original")
    if live:
        print(f"  from src/: {sum(replacements[r[0]][0] == 'src' for r in redirects)}; {unreplaceable} more match but can't be "
              "replaced (folded, too short); sent back to the original: "
              + ", ".join(f"{n} {why}" for why, n in live.left_out.most_common()))


if __name__ == "__main__":
    main()
