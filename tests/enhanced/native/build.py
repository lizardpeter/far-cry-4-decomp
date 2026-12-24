#!/usr/bin/env python3
"""Build the native Windows tests: code of enhanced/ that needs Windows itself, without the game.

    python3 tests/enhanced/native/build.py && wine build/native/raw_input_test.exe

Each needs a desktop, since it moves the mouse and presses keys. The exit code is the number of failures.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from build_recon import CFLAGS, compile_one, nm, run  # noqa: E402

PROGRAMS = {"raw_input_test": ["enhanced/input/raw_input.cpp", "tests/enhanced/native/raw_input_test.cpp"]}
USER32 = {n for n in """RegisterRawInputDevices GetRawInputData GetRawInputBuffer GetMessageA PeekMessageA DispatchMessageA
    DefWindowProcA PostMessageA CreateWindowExA DestroyWindow ShowWindow GetForegroundWindow SetForegroundWindow SetCursorPos
    GetWindowThreadProcessId GetAsyncKeyState MapVirtualKeyA GetSystemMetrics SendInput SystemParametersInfoA""".split()}


def main():
    out = ROOT / "build" / "native"
    out.mkdir(parents=True, exist_ok=True)
    CFLAGS.append(f"-I{ROOT / 'enhanced'}")
    for program, sources in PROGRAMS.items():
        objs = []
        for s in sources:
            objs.append(out / (Path(s).stem + ".obj"))
            if not compile_one((ROOT / s, objs[-1])):
                sys.exit(1)
        imports = {n.removeprefix("__imp_") for o in objs for n, _ in nm(o, "--undefined-only") if n.startswith("__imp_")}
        libs = []
        for dll, names in (("USER32.dll", imports & USER32), ("KERNEL32.dll", imports - USER32)):
            (out / f"{dll}.def").write_text(f"LIBRARY {dll}\nEXPORTS\n" + "".join(f"  {n}\n" for n in sorted(names)))
            libs.append(out / f"{program}.{dll}.lib")
            run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / f"{dll}.def", "-l", libs[-1])
        run("lld-link", "/nodefaultlib", "/entry:Main", "/subsystem:console", f"/out:{out / program}.exe", *objs, *libs)
        print(f"build/native/{program}.exe")


if __name__ == "__main__":
    main()
