#!/usr/bin/env python3
"""The video decoder (enhanced/video) on Linux, with made-up files: right pictures, and nothing worse than those of damaged ones.

    python3 tests/video/run.py [--make <folder>]     --make only writes the files

The checksums below are of pictures that the original library made the same, pixel by pixel: to see that again, or for new
files, `--make` them and give them to tests/enhanced/native/video_test.cpp beside the game's bink2w64.dll. Needs g++ or clang++.
"""
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = {  # width, height, frames, seed: checksum
    (48, 32, 24, 1): "53c807fe",
    (16, 16, 60, 2): "df7be31b",
    (72, 40, 12, 3): "76274797",
    (33, 17, 24, 4): "1b0a4fc1",
}


def main():
    make_only = sys.argv[1:2] == ["--make"]
    out = Path(sys.argv[2]) if make_only else ROOT / "build" / "video"
    out.mkdir(parents=True, exist_ok=True)
    cxx = shutil.which("g++") or shutil.which("clang++")
    flags = ["-std=c++17", "-O2", "-fwrapv", "-g", "-Wall", "-Wextra", "-Werror"]
    include = f"-I{ROOT / 'enhanced'}"
    build = ROOT / "build" / "video"
    build.mkdir(parents=True, exist_ok=True)
    subprocess.run([cxx, *flags, f"-I{ROOT / 'tests/video/random'}", include, ROOT / "tests/video/make.cpp", "-o", build / "make"], check=True)
    arguments = []
    for spec, checksum in FILES.items():
        file = out / ("x".join(map(str, spec)) + ".bik")
        subprocess.run([build / "make", file, *map(str, spec)], check=True, stderr=subprocess.DEVNULL)
        arguments += [file, checksum]
    if make_only:
        return 0
    sources = [ROOT / "enhanced/video" / f"{n}.cpp" for n in ("bink1_video", "bink2_video", "bink_audio", "bink_file")]
    subprocess.run([cxx, *flags, "-DFC4_SIMD_COMPARE", "-ffp-contract=off", "-fsanitize=address,undefined", "-fno-sanitize-recover", include, ROOT / "tests/video/video_test.cpp",
                    *sources, "-lm", "-o", build / "video_test"], check=True)
    return subprocess.run([build / "video_test", *arguments]).returncode


if __name__ == "__main__":
    sys.exit(main())
