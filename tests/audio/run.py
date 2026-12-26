#!/usr/bin/env python3
"""The voice codec (enhanced/audio/voice_codec.cpp, enhanced/external/opus) on Linux, on a network that isn't good.

    python3 tests/audio/run.py

Needs g++ or clang++ and gcc or clang.
"""
import shutil
import subprocess
import sys
import tomllib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OPUS = ROOT / "enhanced" / "external" / "opus"


def main():
    out = ROOT / "build" / "audio"
    out.mkdir(parents=True, exist_ok=True)
    cc, cxx = (shutil.which(a) or shutil.which(b) for a, b in (("gcc", "clang"), ("g++", "clang++")))
    subprocess.run([cxx, "-std=c++17", "-O2", "-ffp-contract=off", "-Wall", "-Werror", "-fsanitize=address,undefined",
                    f"-I{ROOT / 'enhanced'}", ROOT / "tests/audio/downmix_test.cpp", "-o", out / "downmix_test"], check=True)
    subprocess.run([out / "downmix_test"], check=True)
    lib = tomllib.loads((OPUS / "build.toml").read_text())
    flags = [f.replace("$HERE", str(OPUS)) for f in lib["flags"]] + ["-g", "-w", "-fsanitize=address,undefined"]

    def c(source):
        obj = out / (source.replace("/", "_") + ".o")
        subprocess.run([cc, *flags, "-c", OPUS / source, "-o", obj], check=True)
        return obj
    with ThreadPoolExecutor() as pool:
        objects = list(pool.map(c, lib["sources"]))
    if subprocess.run([cxx, "-std=c++17", "-O2", "-g", "-Wall", "-Werror", "-fsanitize=address,undefined", f"-I{ROOT / 'enhanced'}",
                       ROOT / "tests/audio/voice_test.cpp", ROOT / "enhanced/audio/voice_codec.cpp", *objects, "-lm",
                       "-o", out / "voice_test"]).returncode:
        sys.exit("the test doesn't compile")
    return subprocess.run([out / "voice_test"]).returncode


if __name__ == "__main__":
    sys.exit(main())
