"""Native differential tests. Pass --bench to also time optimized builds without sanitizers."""
import argparse
import os
import subprocess
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
out = root / "build" / "simd"


def run(name, *extra):
    subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-UNDEBUG", "-ffp-contract=off", "-Wall", "-Wextra",
                    f"-I{here / 'host'}", f"-I{root / 'enhanced'}", f"-I{root / 'include'}",
                    here / f"{name}.cpp", *extra, "-o", out / name], check=True)
    subprocess.run([out / name], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bench", action="store_true")
    args = parser.parse_args()
    out.mkdir(parents=True, exist_ok=True)
    run("check", here / "reference.cpp", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-no-pie")
    if args.bench:
        run("bench")
