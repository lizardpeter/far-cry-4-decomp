#!/usr/bin/env python3
"""Compile src/ into one Windows DLL that can stand beside the original.

    python3 tools/build_recon.py [--build pc_proto]   ->  build/<build>/recon.dll, defined.tsv, slots.tsv

Every .cpp under src/ is compiled with clang for x64 Windows, MSVC's calling convention and name mangling. Each defined
function and variable is exported under its decorated name, which is how the tests pair it with the original's (the
build's MAP; a file static's plain name can occur more than once). Hybrid link: whatever src/ uses but doesn't define yet goes through a slot, exported as `slot$<name>` and
filled in by whoever loads the DLL: a function with the original's address (it must be in the MAP), an import with the
original's import. So a function can be reconstructed and tested before anything it calls is.

This is the `compiles` gate, not byte matching: that needs the original compiler.
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv, write_tsv  # noqa: E402

# -ffp-contract=off and no fast math: the operations are done as written, which is how the original's order is stated
CFLAGS = ["--target=x86_64-pc-windows-msvc", "-std=c++17", "-O1", "-ffp-contract=off", "-fno-math-errno",
          "-fno-exceptions", "-fno-rtti",
          "-fno-stack-protector", "-ffreestanding", "-fno-builtin", "-fms-extensions", "-fms-compatibility-version=16.00",
          "-Wall", "-Wextra", "-Werror", f"-I{ROOT / 'include'}"]


def run(*cmd):
    subprocess.run([str(c) for c in cmd], check=True)


def nm(obj, flag):
    out = subprocess.run(["llvm-nm", flag, "--format=posix", str(obj)], check=True, capture_output=True, text=True)
    return [line.split()[:2] for line in out.stdout.splitlines() if line.strip()]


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
    for src in sorted((ROOT / "src").rglob("*.cpp")):
        rel = src.relative_to(ROOT)
        obj = out / "obj" / ("_".join(rel.with_suffix("").parts) + ".obj")
        run("clang++", *CFLAGS, "-c", src, "-o", obj)
        objs.append(obj)
        for name, kind in nm(obj, "--defined-only"):
            if kind in "TDRB" and not name.startswith((".", "__real@", "__xmm@", "??_C@", "@feat")):
                if name in defined:
                    sys.exit(f"{name}: defined in {defined[name][1]} and {rel}")
                defined[name] = ("function" if kind == "T" else "data", str(rel))
        undefined |= {name for name, _ in nm(obj, "--undefined-only")}
    undefined -= set(defined) | {"_fltused"}

    asm, slots = ["\t.globl _fltused", "\t.data", "_fltused: .long 0"], []
    for name in sorted(undefined):
        if name.startswith("__imp_"):
            slots.append((name, "import"))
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
    exports += [(n if k == "import" else f"slot${n}") + ",DATA" for n, k in slots]
    (out / "exports.def").write_text("LIBRARY recon\nEXPORTS\n" + "".join(
        f'  "{e.split(",")[0]}"{" DATA" if e.endswith(",DATA") else ""}\n' for e in exports))
    run("lld-link", "/dll", "/noentry", "/nodefaultlib", "/base:0x200000000", f"/def:{out / 'exports.def'}",
        f"/out:{out / 'recon.dll'}", out / "slots.obj", *objs)
    write_tsv(out / "defined.tsv", ["name", "kind", "src", "va"],
              [(n, k, s, ",".join(r["va"] for r in original.get(n, []))) for n, (k, s) in sorted(defined.items())])
    write_tsv(out / "slots.tsv", ["name", "kind"], slots)
    known = sum(1 for n in defined if n in original)
    print(f"{build}: {len(objs)} files, {len(defined)} symbols defined ({known} of them in the original), "
          f"{len(slots)} taken from it")


if __name__ == "__main__":
    main()
