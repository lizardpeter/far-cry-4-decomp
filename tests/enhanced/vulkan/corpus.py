#!/usr/bin/env python3
"""Converts all of the game's shaders to SPIR-V and validates every module (docs/vulkan.md).

    python3 tests/enhanced/vulkan/corpus.py <data_win32> [--every N] [--only text] [--keep folder]

Uses the shadersobj archive of the PC prototype; without it, says so and succeeds. Needs clang++, and SPIRV-Tools with
its headers (Ubuntu: spirv-tools). Fails if a shader isn't converted, or its SPIR-V isn't valid for Vulkan 1.3.
--every N takes one shader in N, --only those whose path contains the text, --keep writes the modules to a folder.
"""
import argparse
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
OUT = ROOT / "build" / "vulkan"
sys.path.insert(0, str(ROOT / "tools"))
import shaders  # noqa: E402

FLAGS = ["-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fno-rtti",
         f"-I{ROOT / 'enhanced'}", f"-I{ROOT / 'include'}"]


def build(name, sources, libraries=()):
    """A host program from files of enhanced/vulkan and of this folder, made again when one of them changed."""
    exe = OUT / name
    used = [p for d in (ROOT / "enhanced" / "vulkan", HERE) for p in d.iterdir() if p.is_file()]
    if not exe.exists() or any(p.stat().st_mtime > exe.stat().st_mtime for p in used):
        OUT.mkdir(parents=True, exist_ok=True)
        subprocess.run(["clang++", *FLAGS, *sources, "-ldl", *libraries, "-o", exe], check=True)
    return exe


def shader_paths(data):
    return [p for p in shaders.names(data) if p.endswith((".vso", ".pso", ".cso")) and "\\index." not in p]


def pack(archive, paths, to):
    """What convert_shaders reads."""
    with to.open("wb") as f:
        for p in paths:
            name, code = p.rsplit("\\", 1)[1].encode(), archive.read(p)
            f.write(struct.pack("<II", len(name), len(code)) + name + code)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("data", type=Path)
    ap.add_argument("--every", type=int, default=1)
    ap.add_argument("--only", default="")
    ap.add_argument("--keep", type=Path)
    opt = ap.parse_args()
    if not (opt.data / "shadersobj.fat").exists():
        print(f"skipped: no shadersobj archive in {opt.data}")
        return
    exe = build("convert_shaders", [ROOT / "enhanced" / "vulkan" / "shader_convert.cpp", HERE / "platform_host.cpp",
                                    HERE / "convert_shaders.cpp", ROOT / "enhanced" / "vulkan" / "vk_api.cpp"],
                ["-lSPIRV-Tools"])
    archive = shaders.Archive(opt.data / "shadersobj")
    paths = [p for p in shader_paths(opt.data) if opt.only in p][::opt.every]
    corpus = OUT / "corpus.bin"
    pack(archive, paths, corpus)
    if opt.keep:
        opt.keep.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([exe, corpus, *([opt.keep] if opt.keep else [])], capture_output=True, text=True)
    corpus.unlink()
    done, good, reasons, example = Counter(), Counter(), Counter(), {}
    for line in r.stdout.splitlines():
        name, words, why = line.split("\t")
        path = next(p for p in paths[sum(done.values()):] if p.endswith(name))
        s = shaders.Dxbc(archive.read(path))
        kind = f"{s.stage}_{s.model.replace('.', '_')}"
        done[kind] += 1
        good[kind] += not why
        if why:
            reasons[kind, why] += 1
            example.setdefault((kind, why), name)
    for kind, n in sorted(done.items()):
        print(f"{kind}  {good[kind]:>6} of {n:>6}")
    print(f"all     {sum(good.values()):>6} of {len(paths):>6} converted and valid")
    for (kind, why), n in reasons.most_common(40):
        print(f"  {n:>6}  {kind}  {why}  ({example[kind, why]})")
    if r.stderr or sum(good.values()) != len(paths):
        sys.exit(r.stderr or "FAILED")


if __name__ == "__main__":
    main()
