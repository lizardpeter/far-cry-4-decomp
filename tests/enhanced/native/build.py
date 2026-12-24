#!/usr/bin/env python3
"""Builds stress.exe: the shared-state replacements under enhanced/ with stress.cpp, for Windows, without a C runtime.

    python3 tests/enhanced/native/build.py [output folder]      default build/pc_proto/native

Needs clang 18, lld and llvm, no Windows SDK. Run it on Windows or with Wine; it writes one 16 MB file next to itself.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from build_recon import CFLAGS  # noqa: E402

GEAR = "enhanced/external/technology-group/framework/gear/private/src/thread/ms/"
SOURCES = ["tests/enhanced/native/stress.cpp", GEAR + "spinlock.cpp", GEAR + "adaptivelock.cpp",
           "enhanced/code/platforms/win32/core/mem/memmngprivateplatform.cpp", "enhanced/code/core/basic/decompress.cpp",
           "enhanced/code/core/file/archive.cpp", "enhanced/threads/topology.cpp"]


def run(*cmd):
    if subprocess.run([str(c) for c in cmd]).returncode:
        sys.exit(f"{cmd[0]} failed")


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build/pc_proto/native"
    out.mkdir(parents=True, exist_ok=True)
    objs = []
    for src in SOURCES:
        obj = out / (Path(src).stem + ".obj")
        run("clang++", *CFLAGS, "-mno-stack-arg-probe", f"-I{ROOT / 'enhanced'}", "-c", ROOT / src, "-o", obj)
        objs.append(obj)
    wanted = {re.sub(r"^__imp_", "", line.split()[0]) for obj in objs for line in subprocess.run(
        ["llvm-nm", "--undefined-only", "--format=posix", str(obj)], check=True, capture_output=True, text=True).stdout.splitlines()
        if line.startswith("__imp_") and re.match(r"__imp_[A-Z]\w+ ", line)}
    (out / "kernel32.def").write_text("LIBRARY KERNEL32.dll\nEXPORTS\n" + "".join(f"  {n}\n" for n in sorted(wanted)))
    run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / "kernel32.def", "-l", out / "kernel32.lib")
    run("lld-link", "/entry:Main", "/subsystem:console", "/nodefaultlib", "/stack:0x100000", "/opt:ref", f"/out:{out / 'stress.exe'}",
        *objs, out / "kernel32.lib")
    print(out / "stress.exe")


if __name__ == "__main__":
    main()
