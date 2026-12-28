#!/usr/bin/env python3
"""What comes from other people, broken in every way: JSON texts and the pictures of custom maps, natively and with sanitizers (P0172, P0173)."""
import os
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/differential"))
sys.path.insert(0, str(ROOT / "tools"))
from test_external_libpng import GRAY, RGB, RGBA, TEXT, png  # noqa: E402

CC, CXX = os.environ.get("CC", "gcc"), os.environ.get("CXX", "g++")
SANITIZE = ["-g", "-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]


def main():
    with tempfile.TemporaryDirectory() as folder:
        folder, objs = Path(folder), []
        for name in ("zlib", "libpng"):
            here = ROOT / "enhanced/external" / name
            lib = tomllib.loads((here / "build.toml").read_text())
            flags = [f.replace("$HERE", str(here)) for f in lib["flags"] if f != "-O2"]
            for source in lib["sources"]:
                objs.append(folder / f"{name}_{source}.o")
                subprocess.run([CC, *SANITIZE, "-w", *flags, "-c", here / source, "-o", objs[-1]], check=True)
        here = ROOT / "tests/untrusted"
        subprocess.run([CXX, "-std=c++17", *SANITIZE, "-Wall", "-Wno-unused-function", f"-I{here / 'shim'}", f"-I{ROOT / 'enhanced'}", "-c",
                        here / "untrusted_test.cpp", "-o", folder / "test.o"], check=True)
        subprocess.run([CXX, *SANITIZE, folder / "test.o", *objs, "-o", folder / "test"], check=True)
        seeds = [png(GRAY, 8), png(RGB, 8, middle=TEXT), png(RGBA, 8, interlace=1, width=21), png(RGB, 8, interlace=1, colors=3)]
        files = []
        for i, seed in enumerate(seeds):
            files.append(folder / f"{i}.png")
            files[-1].write_bytes(seed)
        return subprocess.run([folder / "test", *files]).returncode


if __name__ == "__main__":
    sys.exit(main())
