#!/usr/bin/env python3
"""Compares the shader converter with vkd3d-shader, by running the game's shaders through both.

    python3 tests/enhanced/vulkan/compare.py <data_win32> [--stage ps|vs|cs] [--sample N] [--seeds 1,2] [--log FILE] [name ...]

Uses the shadersobj archive of the PC prototype. Needs clang++, glslangValidator, libvkd3d-dev and a Vulkan 1.3 software
driver (lavapipe), so it isn't part of CI. Each shader and seed is a process of its own with a time limit, and its loops are cut
short (limit_loops). The driver runs on one thread so that shaders whose threads race give one answer. vkd3d-shader is
only this test's second opinion: nothing that ships uses it.
"""
import argparse
import os
import random
import struct
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import dxbc  # noqa: E402
from corpus import OUT, ROOT, build, shader_paths, shaders  # noqa: E402


def compile_tool():
    OUT.mkdir(parents=True, exist_ok=True)
    for name in ("compare_fill.vert", "compare_fill.frag"):
        subprocess.run(["glslangValidator", "-V", "--quiet", "--vn", name.replace(".", "_"), "-o", OUT / f"{name}.h",
                        HERE / name], check=True)
    vulkan = ROOT / "enhanced" / "vulkan"
    return build("compare_shaders", [f"-I{ROOT / 'include/external/vulkan'}", "-I/usr/include/vkd3d", f"-I{OUT}",
                                     "-Wno-missing-field-initializers", vulkan / "shader_convert.cpp", vulkan / "vk_api.cpp",
                                     HERE / "platform_host.cpp", HERE / "compare_shaders.cpp"],
                 ["-lvkd3d-shader", "-l:libvulkan.so.1"])


def feed(inputs, integers):
    """The vertex shader for a set of registers: a quad whose outputs differ per vertex, register and component."""
    path = OUT / f"feed_{inputs:x}_{integers:x}.spv"
    if path.exists():
        return path
    lines, body = [], []
    for reg in range(32):
        if not inputs >> reg & 1:
            continue
        if integers >> reg & 1:
            lines.append(f"layout(location = {reg}) out flat uvec4 r{reg};")
            body.append(f"r{reg} = (uvec4({reg}, {reg + 1}, {reg + 2}, {reg + 3}) * seed) % 3;")
        else:
            lines.append(f"layout(location = {reg}) out vec4 r{reg};")
            body.append(f"r{reg} = value({reg});")
    source = path.with_suffix(f".{os.getpid()}.vert")
    source.write_text("""#version 460
layout(push_constant) uniform Push { uint seed; };
vec4 value(int reg)
{
    float at = float(reg * 4 + gl_VertexIndex) + float(seed) * 0.37;
    return fract(vec4(0.129, 0.317, 0.541, 0.733) * (at + 1.0)) * 1.5 - 0.25;
}
""" + "\n".join(lines) + """
void main()
{
    vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    float w = 1.0 + 0.25 * float(gl_VertexIndex);
    gl_Position = vec4((corner * 2.0 - 1.0) * w, (0.2 + 0.5 * corner.x) * w, w);
    """ + "\n    ".join(body) + "\n}\n")
    subprocess.run(["glslangValidator", "-V", "--quiet", "--target-env", "vulkan1.3", "-o", path, source], check=True)
    source.unlink()
    return path


LOOPS = 256  # iterations of all a shader's loops together, per pixel or thread


def limit_loops(data):
    """The same shader, leaving every loop once LOOPS iterations have gone by: the counts and indexes that end the
    game's loops come from its buffers, which here hold random words. Both translations get the changed bytecode."""
    stage, _, words = dxbc.program(data)
    listed = list(dxbc.instructions(words))
    if not any(i.name == "loop" for i in listed):
        return data
    op = {name: n for n, name in enumerate(dxbc.OPS)}
    temps = next((i.tail[0] for i in listed if i.name == "dcl_temps"), None)
    if temps is None:
        return data
    imm, x, y = 0x4001, 0x0010000A, 0x0010001A          # an immediate, and one component of a temporary to read
    start = [op["mov"] | 5 << 24, 0x00100032, temps, imm, 0]
    step = [op["iadd"] | 7 << 24, 0x00100012, temps, x, temps, imm, 1,
            op["uge"] | 7 << 24, 0x00100022, temps, x, temps, imm, LOOPS,
            op["breakc"] | 1 << 18 | 3 << 24, y, temps]
    out, begun = [], False
    for n, ins in enumerate(listed):
        end = listed[n + 1].offset if n + 1 < len(listed) else len(words)
        body = list(words[ins.offset:end])
        if ins.name == "dcl_temps":
            body[1] = temps + 1
        elif not begun and not ins.name.startswith("dcl_") and ins.name != "customdata":
            begun = True
            out += start
        out += body
        if ins.name == "loop":
            out += step
    parts = []
    for tag, body in dxbc.chunks(data):
        if tag in ("SHDR", "SHEX"):
            version, = struct.unpack_from("<I", body)
            body = struct.pack(f"<{len(out) + 2}I", version, len(out) + 2, *out)
        if tag != "RDEF":  # the reflection data isn't needed
            parts.append((tag, body))
    return dxbc.container(parts)


def as_pixel_shaders(data):
    """A vertex shader's code as pixel shaders, so that it can be compared like one: its inputs come interpolated from
    feed(), and its output registers, whatever they mean, are written to targets, eight at a time (the others go to
    spare temporaries). What only a vertex shader has is tested in test_convert.py."""
    _, _, words = dxbc.program(data)
    listed = list(dxbc.instructions(words))
    op = {name: n for n, name in enumerate(dxbc.OPS)}
    integers = {e[4] for e in dxbc.signature(data, "ISGN") if e[3] != 3}
    inputs = sorted({e[4] for e in dxbc.signature(data, "ISGN") if e[6]})  # those it reads
    outputs = sorted({e[4] for e in dxbc.signature(data, "OSGN")})
    temps = next((i.tail[0] for i in listed if i.name == "dcl_temps"), None)
    if temps is None:  # a shader without any: declared after the first declaration, for the outputs that go nowhere
        at = listed[1].offset
        words = (*words[:at], op["dcl_temps"] | 2 << 24, 0, *words[at:])
        listed, temps = list(dxbc.instructions(words)), 0
    for first in range(0, len(outputs), 8):
        group = outputs[first:first + 8]
        out = []
        for n, ins in enumerate(listed):
            end = listed[n + 1].offset if n + 1 < len(listed) else len(words)
            body = list(words[ins.offset:end])
            if ins.name in ("dcl_input", "dcl_input_sgv"):
                reg = ins.operands[0].indexes[0][0]
                body = [op["dcl_input_ps"] | (1 if reg in integers else 2) << 11 | 3 << 24, *body[1:3]]
            elif ins.name in ("dcl_output", "dcl_output_siv"):
                if ins.operands[0].indexes[0][0] not in group:
                    continue
                body = [op["dcl_output"] | 3 << 24, *body[1:3]]
            elif ins.name == "dcl_temps":
                body[1] = temps + max(outputs) + 1
            if ins.name != "customdata":
                at = 1
                while body[at - 1] >> 31 and at < len(body):
                    at += 1
                for o in ins.operands or ():
                    if o.type == "output":
                        where = at + 1
                        while body[where - 1] >> 31:
                            where += 1
                        if body[where] in group:
                            body[where] = group.index(body[where])
                        else:
                            body[at] &= ~(0xFF << 12)  # a temporary
                            body[where] += temps
                    _, at = dxbc.operand(body, at)
            out += body

        def signature(registers, name, kinds):
            text = 8 + 24 * len(registers)
            rows = [struct.pack("<6I", text, i, 0, kinds(reg), i if name == "SV_Target" else reg, 0xF0F if name != "SV_Target" else 0xF)
                    for i, reg in enumerate(registers)]
            return struct.pack("<II", len(registers), 8) + b"".join(rows) + name.encode().ljust(12, b"\0")

        yield dxbc.container([("ISGN", signature(inputs, "T", lambda reg: 1 if reg in integers else 3)),
                              ("OSGN", signature(group, "SV_Target", lambda reg: 3)),
                              ("SHEX", struct.pack(f"<{len(out) + 2}I", 0x50, len(out) + 2, *out))])


def describe(data):
    """(stage, the textures and samplers used for comparisons, inputs, integer inputs)"""
    stage, _, words = dxbc.program(data)
    textures = samplers = 0
    for ins in dxbc.instructions(words):
        if ins.name in ("sample_c", "sample_c_lz", "gather4_c"):
            textures |= 1 << ins.operands[2].indexes[0][0]
            samplers |= 1 << ins.operands[3].indexes[0][0]
    inputs = integers = 0
    for name, _, system, kind, reg, _, _ in dxbc.signature(data, "ISGN"):
        if system == 0 or stage == "vs":
            inputs |= 1 << reg
            if kind != 3:
                integers |= 1 << reg
    return stage, textures, samplers, inputs, integers


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("data", type=Path)
    ap.add_argument("--stage", choices=("ps", "vs", "cs"))
    ap.add_argument("--sample", type=int)
    ap.add_argument("--seeds", default="1,2")
    ap.add_argument("--log", type=Path)
    ap.add_argument("--timeout", type=float, default=60)
    ap.add_argument("--jobs", type=int, default=1)
    ap.add_argument("names", nargs="*", help="as x0000326e.pso")
    args = ap.parse_args()
    exe = compile_tool()
    archive = shaders.Archive(args.data / "shadersobj")
    paths = {p.rsplit("\\", 1)[1]: p for p in shader_paths(args.data)}
    names = args.names or sorted(paths)
    if args.stage:
        names = [n for n in names if n.endswith(args.stage[0] + "so")]
    if args.sample:
        random.Random(1).shuffle(names)
    jobs, files = [], []
    for name in names[:args.sample]:
        data = archive.read(paths[name])
        stage, textures, samplers, inputs, integers = describe(data)
        vertex = feed(inputs, integers) if stage != "cs" else "-"
        for part, code in enumerate(as_pixel_shaders(data) if stage == "vs" else [data]):
            path = OUT / f"{name}.{part}.dxbc"
            path.write_bytes(limit_loops(code))
            files.append(path)
            jobs += [(path, stage, seed, f"{textures:x}", f"{samplers:x}", vertex) for seed in args.seeds.split(",")]
    env = {**os.environ, "LP_NUM_THREADS": "1", "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.json"}

    def run(job):
        path, stage, seed, textures, samplers, vertex = job
        try:
            r = subprocess.run([exe, path, seed, textures, samplers, vertex], capture_output=True,
                               text=True, timeout=args.timeout, env=env)
        except subprocess.TimeoutExpired:
            return job, "timeout"
        line = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else ""
        return job, line or f"crashed {r.returncode} {r.stderr.strip()[-200:]}"

    counts, log = Counter(), open(args.log, "w") if args.log else None
    with ThreadPoolExecutor(args.jobs) as pool:
        for job, line in pool.map(run, jobs):
            word = line.split()[0]
            counts[(job[1], word)] += 1
            if log:
                print(job[0].stem, job[1], job[2], line, file=log, flush=True)
            elif word not in ("same", "close"):
                print(job[0].stem, job[1], job[2], line, flush=True)
    for path in files:
        path.unlink()
    for (stage, word), n in sorted(counts.items()):
        print(f"{stage} {word}: {n}")
    sys.exit(1 if any(w in ("DIFFERENT", "crashed") for _, w in counts) else 0)


if __name__ == "__main__":
    main()
