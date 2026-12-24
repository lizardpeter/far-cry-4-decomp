#!/usr/bin/env python3
"""Build the native tests of enhanced/present: build/native/present_test.exe, for any 64-bit Windows.

    python3 tests/enhanced/native/build.py

Needs clang, lld and llvm, no SDK. The same sources as the game's DLL, with a program around them instead of the game.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from build_recon import CFLAGS, compile_one, nm, run  # noqa: E402

SOURCES = ["tests/enhanced/native/present_test.cpp", "enhanced/present/present.cpp", "enhanced/present/window.cpp",
           "enhanced/present/reflex.cpp"]
KERNEL32 = """CloseHandle CreateEventA CreateThread ExitProcess GetModuleHandleW GetProcAddress GetStdHandle GetTickCount
LoadLibraryExW LoadLibraryW Sleep VirtualAlloc VirtualFree WaitForSingleObject WriteFile""".split()
DLLS = {"D3D11CreateDevice": "d3d11"}


def main():
    out = ROOT / "build" / "native"
    out.mkdir(parents=True, exist_ok=True)
    CFLAGS.append(f"-I{ROOT / 'enhanced'}")
    objs, defined, undefined = [], set(), set()
    for src in SOURCES:
        obj = out / (Path(src).stem + ".obj")
        if not compile_one((ROOT / src, obj)):
            sys.exit(1)
        objs.append(obj)
        defined |= {n for n, _ in nm(obj, "--defined-only")}
        undefined |= {n for n, _ in nm(obj, "--undefined-only")}
    libs = {}
    for name in sorted(n.removeprefix("__imp_") for n in undefined - defined):
        libs.setdefault("kernel32" if name in KERNEL32 else DLLS.get(name, "user32"), []).append(name)
    for dll, names in libs.items():
        (out / f"{dll}.def").write_text(f"LIBRARY {dll}.dll\nEXPORTS\n" + "".join(f"  {n}\n" for n in names))
        run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / f"{dll}.def", "-l", out / f"{dll}.lib")
    exe = out / "present_test.exe"
    run("lld-link", "/subsystem:console", "/entry:Start", "/nodefaultlib", f"/out:{exe}", *objs,
        *(out / f"{d}.lib" for d in libs))
    print(exe.relative_to(ROOT))


if __name__ == "__main__":
    main()
