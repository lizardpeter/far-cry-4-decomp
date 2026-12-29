#!/usr/bin/env python3
"""What the games send each other is sealed: enhanced/online/paths.cpp and seal.cpp, as in the game, with the server's own code.

    python3 tests/online/players.py

Needs g++ or clang++, and cargo. Linux only; no network but 127.0.0.1. nat.py has real routers instead."""
import shutil
import socket
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
KEY = "a8" * 32  # the server's private key


def build(tools, test):
    """`test` with the same C++ and C as in the game; only of fc4.h, which is for Windows, no more than they need."""
    compiler = shutil.which("g++") or shutil.which("clang++")
    c = "clang" if "clang" in compiler else "gcc"
    (tools / "fc4.h").write_text("using uint64 = unsigned long long;\n")
    flags = ["-O1", "-g", "-Wall", "-Werror", "-fsanitize=address,undefined"]
    subprocess.run([c, *flags, "-c", ROOT / "enhanced/external/monocypher/src/monocypher.c", "-o", tools / "monocypher.o"], check=True)
    subprocess.run([compiler, "-std=c++17", *flags, f"-I{tools}", f"-I{ROOT / 'enhanced'}", ROOT / "tests/online" / test,
                    ROOT / "enhanced/online/paths.cpp", ROOT / "enhanced/online/seal.cpp", tools / "monocypher.o",
                    "-o", tools / "test"], check=True)
    subprocess.run(["cargo", "build", "--locked", "--example", "tunnel_only"], cwd=ROOT / "server", check=True)
    return tools / "test", ROOT / "server/target/debug/examples/tunnel_only"


def main():
    with tempfile.TemporaryDirectory() as folder:
        test, server = build(Path(folder), "players_test.cpp")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        process = subprocess.Popen([server, f"127.0.0.1:{port}", KEY])
        try:
            return subprocess.run([test, str(port), KEY]).returncode
        finally:
            process.kill()
            process.wait()


if __name__ == "__main__":
    raise SystemExit(main())
