#!/usr/bin/env python3
"""Compile src/ into one Windows DLL that can stand beside the original.

    python3 tools/build_recon.py [--build pc_proto]   ->  build/<build>/recon.dll, defined.tsv, slots.tsv

Every .cpp under src/ is compiled with clang for x64 Windows, MSVC's calling convention and name mangling, and so are the
open-source libraries under src/external (tools/external.py). Each defined function and variable is exported under its
decorated name, which is how the tests pair it with the original's (the build's MAP; a file static's plain name can occur
more than once). Hybrid link: whatever src/ uses but doesn't define yet goes through a slot, exported as `slot$<name>` and
filled in by whoever loads the DLL: a function with the original's address (it must be in the MAP), an import with the
original's import, FC4_EXTERN data with the original's address. So a function can be reconstructed and tested before anything it calls is.

This is the `compiles` gate, not byte matching: that needs the original compiler.
"""
import argparse
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import external  # noqa: E402
from init_locals import expose_locals  # noqa: E402
from tables import read_tsv, write_tsv  # noqa: E402

# -ffp-contract=off and no fast math: the operations are done as written, which is how the original's order is stated
CFLAGS = ["--target=x86_64-pc-windows-msvc", "-std=c++17", "-O1", "-ffp-contract=off", "-fno-math-errno",
          "-fno-exceptions", "-fno-rtti", "-fno-sized-deallocation",
          "-fno-stack-protector", "-ffreestanding", "-fno-builtin", "-fms-extensions", "-fms-compatibility-version=16.00",
          "-Wall", "-Wextra", "-Werror", "-Wno-invalid-offsetof", "-Wno-unused-private-field", f"-I{ROOT / 'include'}"]


def run(*cmd):
    if subprocess.run([str(c) for c in cmd]).returncode:
        sys.exit(f"{cmd[0]} failed")


def compile_one(job):
    """Compile a file unless its object is newer than everything it was made from. True if it is up to date."""
    src, obj = job
    dep = obj.with_suffix(".d")
    if obj.exists() and dep.exists():
        made = obj.stat().st_mtime
        used = [Path(p) for p in dep.read_text().replace("\\\n", " ").split()[1:]] + [Path(__file__)]
        if all(p.exists() and p.stat().st_mtime < made for p in used):
            return True
    obj.unlink(missing_ok=True)
    video = ["-O2", "-fwrapv"] if "enhanced/video/" in str(src) else []  # vectors, whose 16 bits may overflow
    cmd = ["clang++", *CFLAGS, *video, "-MD", "-MF", dep, "-c", src, "-o", obj]
    return subprocess.run([str(c) for c in cmd]).returncode == 0


def nm(obj, flag):
    out = subprocess.run(["llvm-nm", flag, "--format=posix", str(obj)], check=True, capture_output=True, text=True)
    return [line.split()[:2] for line in out.stdout.splitlines() if line.strip()]


def scope(names):
    """{decorated name: qualified name without parameters}"""
    names = sorted(n for n in names if n.startswith("?") and not n.startswith("??"))
    out = subprocess.run(["llvm-undname", "--no-calling-convention", "--no-return-type", "--no-access-specifier",
                          "--no-member-type", "--no-variable-type"], input="\n".join(names) + "\n",
                         capture_output=True, text=True).stdout.split("\n")
    res, i, known = {}, 0, set(names)
    while i < len(out) - 1:
        if out[i] in known:
            res[out[i]] = out[i + 1].split("(")[0]
            i += 2
        else:
            i += 1
    return res


def check_prototypes(defined, original):
    """A function whose qualified name is the original's but whose decorated name isn't has a wrong parameter, return
    type, constness or access. It would silently drop out of the tests, so it stops the build. tools/recon_allow.txt
    lists the exceptions, one decorated name a line, with the reason after a tab (e.g. an overload only the Xbox 360
    builds have)."""
    allow = ROOT / "tools" / "recon_allow.txt"
    allowed = {l.split("\t")[0] for l in allow.read_text().splitlines()} if allow.exists() else set()
    ours = [n for n, (k, _) in defined.items() if k == "function" and n not in original and n not in allowed]
    if not ours:
        return
    mine = scope(ours)
    tails = {t.split("::")[-1] for t in mine.values()}
    theirs = {}
    for n, q in scope(n for n, r in original.items() if "f" in r[0]["flags"]
                      and any(n.startswith(f"?{t}@") for t in tails)).items():
        theirs.setdefault(q, []).append(n)
    bad = [(n, theirs[q]) for n, q in mine.items() if q in theirs]
    for n, t in bad:
        print(f"prototype differs from the original's: {n}\n    in {defined[n][1]}; the original has: " + ", ".join(t[:6]))
    if bad:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="pc_proto")
    build = ap.parse_args().build
    out = ROOT / "build" / build
    (out / "obj").mkdir(parents=True, exist_ok=True)
    original = {}
    for r in read_tsv(ROOT / "analysis" / build / "map" / "publics.tsv"):
        original.setdefault(r["name"], []).append(r)
    objs, defined, undefined = [], {}, set()
    sources = sorted(p for p in (ROOT / "src").rglob("*.cpp") if not external.owns(p))
    jobs = [(s, out / "obj" / ("_".join(s.relative_to(ROOT).with_suffix("").parts) + ".obj")) for s in sources]
    with ThreadPoolExecutor(2) as pool:
        if not all(list(pool.map(compile_one, jobs))):
            sys.exit(1)
    theirs, addresses = external.build(out, original)
    for src, obj in jobs + theirs:
        rel = src.relative_to(ROOT)
        obj = expose_locals(build, rel, obj, original)
        objs.append(obj)
        for name, kind in nm(obj, "--defined-only"):
            if kind in "TDRB" and not name.startswith((".", "__real@", "__xmm@", "??_C@", "@feat")):
                # an inline or template function is emitted by every file that uses it; the linker keeps one, and
                # refuses real duplicates
                defined.setdefault(name, ("function" if kind == "T" else "data", str(rel)))
        undefined |= {name for name, _ in nm(obj, "--undefined-only")}
    undefined -= set(defined) | {"_fltused"} | {"__imp_" + n for n in defined}
    check_prototypes(defined, original)

    asm, slots = ["\t.globl _fltused", "\t.data", "_fltused: .long 0"], []
    absent = external.absent()
    for name in sorted(undefined):
        if name.removeprefix("__imp_") in absent and name.removeprefix("__imp_") not in original:
            asm += ["\t.text", f'\t.globl "{name}"', f'"{name}": int3', "\t.data"]
        elif name.startswith("__imp_"):
            plain = name.removeprefix("__imp_")
            rows = original.get(plain, [])
            # the MAP has an import's slot; `exit` is a variable of the game's too
            data = name not in original and any("f" not in r["flags"] for r in rows)
            if data and len(rows) > 1:
                sys.exit(f"{plain}: FC4_EXTERN of a name with {len(rows)} addresses")
            slots.append((name, "data" if data else "import"))
            asm += [f'\t.globl "{name}"', "\t.p2align 3", f'"{name}": .quad 0']
        elif len(original.get(name, [])) == 1 and "f" in original[name][0]["flags"]:
            slots.append((name, "function"))
            asm += [f'\t.globl "slot${name}"', "\t.p2align 3", f'"slot${name}": .quad 0', "\t.text",
                    f'\t.globl "{name}"', f'"{name}": jmpq *"slot${name}"(%rip)', "\t.data"]
        else:
            sys.exit(f"{name}: used by src/ but neither defined there nor a function of {build}")
    (out / "slots.s").write_text("\n".join(asm) + "\n")
    run("clang", "--target=x86_64-pc-windows-msvc", "-c", out / "slots.s", "-o", out / "slots.obj")
    exports = [f"{n}" + (",DATA" if k == "data" else "") for n, (k, _) in sorted(defined.items())]
    exports += [(f"slot${n}" if k == "function" else n) + ",DATA" for n, k in slots]
    (out / "exports.def").write_text("LIBRARY recon\nEXPORTS\n" + "".join(
        f'  "{e.split(",")[0]}"{" DATA" if e.endswith(",DATA") else ""}\n' for e in exports))
    run("lld-link", "/dll", "/noentry", "/nodefaultlib", "/opt:noicf", "/base:0x200000000", f"/def:{out / 'exports.def'}",
        f"/out:{out / 'recon.dll'}", out / "slots.obj", *objs)
    write_tsv(out / "defined.tsv", ["name", "kind", "src", "va"],
              [(n, k, s, addresses.get(n) or ",".join(r["va"] for r in original.get(n, [])))
               for n, (k, s) in sorted(defined.items())])
    write_tsv(out / "slots.tsv", ["name", "kind"], slots)
    known = sum(1 for n in defined if n in original or n in addresses)
    print(f"{build}: {len(objs)} files, {len(defined)} symbols defined ({known} of them in the original), "
          f"{len(slots)} taken from it")


if __name__ == "__main__":
    main()
