#!/usr/bin/env python3
"""Tests of the engine's device layer over Vulkan (enhanced/vulkan/engine): the replaced functions called as the game
calls them, in a Windows program of their own (docs/vulkan.md).

    python3 tools/build_enhanced.py && python3 tests/enhanced/vulkan/engine.py <data_win32> [--wine wine64]

The program has no code of the game's: what a replacement leaves to the original is src/'s reconstruction, with the
replacements patched over it as the enhanced DLL patches them over the game. What src/ hasn't got either is
test_engine.cpp's, or stops the test with its name. Needs wine with a display (Xvfb will do) and a Vulkan 1.3
driver; any message of the validation layer is a failure.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(HERE)]
from build_recon import CFLAGS, compile_one, nm, run  # noqa: E402
from corpus import shader_paths, shaders  # noqa: E402
from tables import read_tsv  # noqa: E402

BUILD = ROOT / "build" / "pc_proto"
DEVICE3D = ROOT / "src" / "code" / "platforms" / "windows" / "graphicstoolbox" / "device3d"
SHADERS = ["x00000100.vso", "x000009a5.pso", "x000000e1.cso", "x000000d8.cso"]
SYSTEM = {"KERNEL32.dll", "USER32.dll", "MSVCR100.dll"}
# Instances of the engine's containers, which test_engine.cpp has without their types
ALIASES = [(r"\?Reference@\?\$SacMap@KPEAUID3D11", "TestMapReference"),
           (r"\?InternalClear@\?\$SacRBTree@.*ID3D11", "TestMapClear"),
           (r"\?Find@\?\$ndVectorMap@_KU", "TestStatesFind"), (r"\?\?A\?\$ndVectorMap@_KU", "TestStatesReference"),
           (r"\?MoreItems@\?\$ndVector@VCSwapChain", "TestSwapChainsMoreItems"),
           (r"\?MoreItems@\?\$ndVector@UKillEntry", "TestPairsMoreItems"),
           (r"\?Resize@\?\$ndVector@DV", "TestCharsResize"),
           (r"\?ClearAndFree@\?\$ndVector@DV", "TestCharsFree")]


def quote(name):
    return '"' + name + '"'


def build():
    out = BUILD / "enhanced" / "engine_test"
    out.mkdir(parents=True, exist_ok=True)
    if f"-I{ROOT / 'enhanced'}" not in CFLAGS:
        CFLAGS.append(f"-I{ROOT / 'enhanced'}")
    CFLAGS.append("-fno-inline")  # calls stay calls, for the replacements to be patched under them
    objs = [o for p in ("vulkan_*", "present_*", "framepacing_framepacer", "runtime_settings")
            for o in sorted((BUILD / "enhanced" / "obj").glob(p + ".obj"))]
    for source in [HERE / "test_engine.cpp", *sorted(DEVICE3D.glob("*.cpp"))]:
        objs.append(out / (source.stem + ".obj"))
        if not compile_one((source, objs[-1])):
            sys.exit(1)
    defined, needed = {}, set()
    for obj in objs:
        for name, kind in nm(obj, "--defined-only"):
            if kind in "TDRB":
                defined.setdefault(name, kind)
        needed |= {n for n, _ in nm(obj, "--undefined-only")}
    needed -= set(defined)
    imports = {r["name"]: r["dll"] for r in read_tsv(ROOT / "enhanced" / "runtime" / "imports.tsv")}
    originals = {r["name"]: r for r in read_tsv(ROOT / "analysis" / "pc_proto" / "map" / "publics.tsv")
                 if r["name"].isidentifier()}
    for name in originals:  # the game's own imports carry the DLL in the MAP
        dll = originals[name]["obj"]
        if dll.endswith(".dll"):
            imports.setdefault(name, dll)
    imports |= {n: "KERNEL32.dll" for n in ("SetUnhandledExceptionFilter", "GetModuleHandleA", "Sleep",
                                            "QueryPerformanceCounter", "QueryPerformanceFrequency")}
    user = "GetClientRect GetMonitorInfoA GetWindowLongA MonitorFromWindow PostMessageA SetWindowLongA SetWindowPos " \
           "ShowWindow AdjustWindowRectEx EnumDisplayDevicesA EnumDisplaySettingsA CreateWindowExA IsIconic " \
           "GetForegroundWindow SetForegroundWindow GetWindowLongPtrA MessageBoxA PeekMessageA DispatchMessageA " \
           "SendMessageA".split()
    crt = "memcpy memset memmove memcmp strcmp exit malloc free calloc printf fflush fopen fread fclose atexit " \
          "setvbuf __iob_func".split()
    imports |= {n: "USER32.dll" for n in user} | {n: "MSVCR100.dll" for n in crt}

    data, text, libs = ["\t.data"], ["\t.text"], defaultdict(set)
    replaced = {n.removeprefix("vulkan$"): n for n in defined if n.startswith("vulkan$")}
    for name in sorted(needed - {"_fltused", "__chkstk", "test_replaced"}):
        plain = name.removeprefix("__imp_")
        alias = next((a for pattern, a in ALIASES if re.match(pattern, plain)), None)
        if imports.get(plain) in SYSTEM:
            libs[imports[plain]].add(plain)
        elif name != plain and plain in defined:
            data += ["\t.balign 8", f"\t.globl {quote(name)}", f"{quote(name)}: .quad {quote(plain)}"]
        elif plain.startswith("original$"):  # the original of a function that is replaced
            data += ["\t.balign 8", f"\t.globl {quote(name)}", f"{quote(name)}: .quad TestOriginalQuality"]
        elif name != plain:  # a variable of the original's: zeros
            if plain.isidentifier() and plain not in ("g_hasFocus", "gfx_D3D11DumpLiveObjects"):
                sys.exit(f"{plain}: from which DLL?")
            data += ["\t.balign 16", f"\t.globl {quote(name)}", f"{quote(name)}: .quad .Lzero{len(data)}",
                     "\t.balign 16", f".Lzero{len(data)}: .zero 4096"]
        else:
            text += [f"\t.globl {quote(name)}", f"{quote(name)}:"]
            if alias or plain in replaced:
                text += [f"\tjmp {quote(alias or replaced[plain])}"]
            else:
                label = f".Lname{len(data)}"
                data += [f"{label}: .asciz {quote(plain)}"]
                text += [f"\tleaq {label}(%rip), %rcx", "\tsubq $40, %rsp", "\tcall TestMissing"]
    text += ["\t.globl __chkstk", "__chkstk:", "\tpushq %rcx", "\tpushq %rax", "\tcmpq $0x1000, %rax",
             "\tleaq 24(%rsp), %rcx", "\tjb 2f", "1:\tsubq $0x1000, %rcx", "\ttestq %rcx, (%rcx)", "\tsubq $0x1000, %rax",
             "\tcmpq $0x1000, %rax", "\tja 1b", "2:\tsubq %rax, %rcx", "\ttestq %rcx, (%rcx)", "\tpopq %rax", "\tpopq %rcx", "\tretq"]
    # which functions to patch, and with what
    data += ["\t.balign 8", "\t.globl _fltused, test_replaced", "_fltused: .quad 0", "test_replaced:"]
    data += [f"\t.quad {quote(n)}, {quote(r)}" for n, r in sorted(replaced.items()) if n in defined]
    data += ["\t.quad 0"]
    (out / "link.s").write_text("\n".join(data + text) + "\n")
    run("clang", "--target=x86_64-pc-windows-msvc", "-c", out / "link.s", "-o", out / "link.obj")
    archives = []
    for dll, names in sorted(libs.items()):
        (out / f"{dll}.def").write_text(f"LIBRARY {dll}\nEXPORTS\n" + "".join(f"  {n}\n" for n in sorted(names)))
        run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / f"{dll}.def", "-l", out / f"{dll}.lib")
        archives.append(out / f"{dll}.lib")
    exe = out / "test_engine.exe"
    run("lld-link", "/subsystem:console", "/entry:TestMain", "/nodefaultlib", "/opt:noref", "/stack:0x400000",
        f"/map:{out / 'link.map'}", f"/out:{exe}", out / "link.obj", *objs, *archives)
    return exe


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("data", type=Path)
    ap.add_argument("--wine", default="wine64")
    opt = ap.parse_args()
    if not (opt.data / "shadersobj.fat").exists():
        print(f"skipped: no shadersobj archive in {opt.data}")
        return
    exe = build()
    archive = shaders.Archive(opt.data / "shadersobj")
    paths = {p.rsplit("\\", 1)[1]: p for p in shader_paths(opt.data)}
    with tempfile.TemporaryDirectory() as folder:
        for name in SHADERS:
            (Path(folder) / name).write_bytes(archive.read(paths[name]))
        # wine doesn't start with every environment
        keep = "HOME PATH DISPLAY XAUTHORITY WINEPREFIX XDG_RUNTIME_DIR VK_DRIVER_FILES".split()
        env = {**{k: os.environ[k] for k in keep if k in os.environ}, "WINEDEBUG": "-all",
               "VK_INSTANCE_LAYERS": "VK_LAYER_KHRONOS_validation", "VK_LAYER_VALIDATE_SYNC": "1"}
        r = subprocess.run([opt.wine, exe], capture_output=True, text=True, errors="replace", env=env, cwd=folder,
                           timeout=240)
    out = r.stdout + r.stderr
    print(out.rstrip())
    messages = [line for line in out.splitlines() if "VUID" in line or "SYNC-HAZARD" in line or "Validation" in line]
    if r.returncode or messages:
        sys.exit(f"FAILED: exit {r.returncode}, {len(messages)} validation messages")


if __name__ == "__main__":
    main()
