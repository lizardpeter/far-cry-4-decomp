#!/usr/bin/env python3
"""Build the native tests: the same sources as the game's DLL, with a program around them instead of the game.

    python3 tests/enhanced/native/build.py [program...] && wine build/native/<program>.exe

They run on any 64-bit Windows, or on Wine; the exit code is the number of failures. Needs clang, lld and llvm, no SDK.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from build_recon import CFLAGS, compile_one, nm, run  # noqa: E402
from tables import read_tsv  # noqa: E402

GEAR = "enhanced/external/technology-group/framework/gear/private/src/thread/ms/"
PROGRAMS = {
    "files_test": [],
    # with the game's systemdetection64.dll in the current folder it compares with that
    "hardware_test": ["enhanced/hardware/hardware.cpp", "enhanced/threads/topology.cpp"],
    # needs a desktop: it moves the mouse and presses keys. On Wine with its `null` graphics driver, as X11 adds movement
    "raw_input_test": ["enhanced/input/raw_input.cpp"],
    "present_test": ["enhanced/present/present.cpp", "enhanced/present/window.cpp", "enhanced/present/reflex.cpp"],
    "saves_test": ["enhanced/files/saves.cpp"],
    "sound_test": ["enhanced/audio/stream.cpp"],
    # threads that share the locks, pools, heap and reads; writes a file of 16 MB in the current folder
    "stress": [GEAR + "spinlock.cpp", GEAR + "adaptivelock.cpp", "enhanced/code/platforms/win32/core/mem/memmngprivateplatform.cpp",
               "enhanced/code/core/basic/decompress.cpp", "enhanced/code/core/file/archive.cpp", "enhanced/threads/topology.cpp"],
    # with a video and the game's bink2w64.dll in the current folder it compares with that
    "video_test": [f"enhanced/video/{f}.cpp" for f in ("bink1_video", "bink2_video", "bink_audio", "bink_file")],
}
# Which DLL a Windows function is in: the game's DLL's list, and what only the tests use.
DLLS = {r["name"]: r["dll"].lower().removesuffix(".dll") for r in read_tsv(ROOT / "enhanced/runtime/imports.tsv")}
for dll, names in {
        "d3d11": """
            D3D11CreateDevice""",
        "msvcrt": """
            cos sin sqrt""",
        "ole32": """
            CoInitializeEx CoUninitialize CoCreateInstance CoTaskMemFree""",
        "kernel32": """
            CreateDirectoryW CreateFileA GetCommandLineA WriteFile CreateThread DeleteCriticalSection DeleteFileW FindNextFileW SetFilePointerEx FlushFileBuffers GetFileAttributesW EnterCriticalSection ExitProcess
            FindClose FindFirstFileW GetCurrentProcessId GetStdHandle GetTickCount InitializeCriticalSection
            LeaveCriticalSection MultiByteToWideChar QueryPerformanceCounter QueryPerformanceFrequency
            RemoveDirectoryW SetThreadPriority WaitForMultipleObjects WideCharToMultiByte""",
        "shell32": """
            SHGetFolderPathW""",
        "user32": """
            CreateWindowExA DefWindowProcA DestroyWindow DispatchMessageA GetClientRect GetForegroundWindow
            GetMonitorInfoA GetSystemMetrics GetWindowLongPtrA GetWindowThreadProcessId MonitorFromWindow
            PeekMessageA PostMessageA RegisterClassA SendInput SetCursorPos SetForegroundWindow
            SetWindowLongA SetWindowPos ShowWindow SystemParametersInfoA TranslateMessage wsprintfA""",
}.items():
    DLLS.update(dict.fromkeys(names.split(), dll))


def main():
    CFLAGS.extend([f"-I{ROOT / 'enhanced'}", "-mno-stack-arg-probe"])
    for program in sys.argv[1:] or PROGRAMS:
        out = ROOT / "build/native" / program
        out.mkdir(parents=True, exist_ok=True)
        objs = []
        for src in [f"tests/enhanced/native/{program}.cpp", *PROGRAMS[program]]:
            objs.append(out / (Path(src).stem + ".obj"))
            if not compile_one((ROOT / src, objs[-1])):
                sys.exit(1)
        defined = {n for o in objs for n, _ in nm(o, "--defined-only")}
        wanted = {n.removeprefix("__imp_") for o in objs for n, _ in nm(o, "--undefined-only") if n not in defined}
        libs = {}
        for name in sorted(n for n in wanted if n[0].isalpha() and "$" not in n):  # others are the linker's to complain about
            if name not in DLLS:
                sys.exit(f"{program}: which DLL is {name} in?")
            libs.setdefault(DLLS[name], []).append(name)
        for dll, names in libs.items():
            (out / f"{dll}.def").write_text(f"LIBRARY {dll}.dll\nEXPORTS\n" + "".join(f"  {n}\n" for n in names))
            run("llvm-dlltool", "-m", "i386:x86-64", "-d", out / f"{dll}.def", "-l", out / f"{dll}.lib")
        exe = ROOT / "build/native" / f"{program}.exe"
        run("lld-link", "/subsystem:console", "/entry:Main", "/nodefaultlib", "/opt:ref", "/stack:0x100000,0x100000", f"/out:{exe}",
            *objs, *(out / f"{d}.lib" for d in libs))
        print(exe.relative_to(ROOT))


if __name__ == "__main__":
    main()
