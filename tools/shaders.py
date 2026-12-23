#!/usr/bin/env python3
"""Compiled shaders of the PC build (docs/shaders.md).

    python3 tools/shaders.py list  <data_win32>                    every shader: variation, part, file, bytes
    python3 tools/shaders.py show  <data_win32> <path or part of it> [...]   one file: chunks, resources, constants, code size
    python3 tools/shaders.py get   <data_win32> <path> <out>       the DXBC itself, decompressed
    python3 tools/shaders.py names <data_win32> [text ...]         every variation: its ID, name, options and compiled files
    python3 tools/shaders.py stats <data_win32>                    counts over all of them: models, opcodes, bindings, names

Reads shadersobj.fat and .dat (docs/archives.md). LZO comes from the system's liblzo2 if there is one.
"""
import ctypes
import ctypes.util
import re
import struct
import sys
import zlib
from collections import Counter, defaultdict
from pathlib import Path

PARTS = ["vso", "pso", "vds", "pds", "cso", "gso", "hso", "dso", "rs", "dep"]  # ShaderPart::Name, by ShaderPart::Type
OBJ = "engine\\shaders\\obj\\"

# D3D10_SB_OPCODE_TYPE and D3D11_SB_OPCODE_TYPE, in order (names of the disassembly)
OPCODES = """add and break breakc call callc case continue continuec cut default deriv_rtx deriv_rty discard div dp2 dp3 dp4
else emit emitthencut endif endloop endswitch eq exp frc ftoi ftou ge iadd if ieq ige ilt imad imax imin imul ine ineg
ishl ishr itof label ld ld_ms log loop lt mad min max customdata mov movc mul ne nop not or resinfo ret retc round_ne
round_ni round_pi round_z rsq sample sample_c sample_c_lz sample_l sample_d sample_b sqrt switch sincos udiv ult uge
umul umad umax umin ushr utof xor dcl_resource dcl_constantbuffer dcl_sampler dcl_index_range dcl_outputtopology
dcl_inputprimitive dcl_maxout dcl_input dcl_input_sgv dcl_input_siv dcl_input_ps dcl_input_ps_sgv dcl_input_ps_siv
dcl_output dcl_output_sgv dcl_output_siv dcl_temps dcl_indexableTemp dcl_globalFlags reserved0 lod gather4 sample_pos
sample_info reserved1 hs_decls hs_control_point_phase hs_fork_phase hs_join_phase emit_stream cut_stream
emitThenCut_stream interface_call bufinfo deriv_rtx_coarse deriv_rtx_fine deriv_rty_coarse deriv_rty_fine gather4_c
gather4_po gather4_po_c rcp f32tof16 f16tof32 uaddc usubb countbits firstbit_hi firstbit_lo firstbit_shi ubfe ibfe bfi
bfrev swapc dcl_stream dcl_function_body dcl_function_table dcl_interface dcl_input_control_point_count
dcl_output_control_point_count dcl_tessellator_domain dcl_tessellator_partitioning dcl_tessellator_output_primitive
dcl_hs_max_tessfactor dcl_hs_fork_phase_instance_count dcl_hs_join_phase_instance_count dcl_thread_group dcl_uav_typed
dcl_uav_raw dcl_uav_structured dcl_tgsm_raw dcl_tgsm_structured dcl_resource_raw dcl_resource_structured ld_uav_typed
store_uav_typed ld_raw store_raw ld_structured store_structured atomic_and atomic_or atomic_xor atomic_cmp_store
atomic_iadd atomic_imax atomic_imin atomic_umax atomic_umin imm_atomic_alloc imm_atomic_consume imm_atomic_iadd
imm_atomic_and imm_atomic_or imm_atomic_xor imm_atomic_exch imm_atomic_cmp_exch imm_atomic_imax imm_atomic_imin
imm_atomic_umax imm_atomic_umin sync dadd dmax dmin dmul deq dge dlt dne dmov dmovc dtof ftod eval_snapped
eval_sample_index eval_centroid dcl_gsinstances""".split()
STAGE = {0: "ps", 1: "vs", 2: "gs", 3: "hs", 4: "ds", 5: "cs"}
DIMS = ["unknown", "buffer", "1d", "1darray", "2d", "2darray", "2dms", "2dmsarray", "3d", "cube", "cubearray", "bufferex"]
INPUTS = ["cbuffer", "tbuffer", "texture", "sampler", "uav_typed", "structured", "uav_structured", "byteaddress",
          "uav_byteaddress", "uav_append", "uav_consume", "uav_counter"]
RETURNS = {0: "", 1: "unorm", 2: "snorm", 3: "sint", 4: "uint", 5: "float", 6: "mixed", 7: "double"}


def lzo1x(data, size):
    """LZO1X decompression, in Python for machines without the library."""
    out, i = bytearray(), 0

    def more(base):
        nonlocal i
        n = base
        while data[i] == 0:
            n, i = n + 255, i + 1
        i += 1
        return n + data[i - 1]

    def copy(dist, n):
        for _ in range(n):
            out.append(out[-dist])

    state = 0  # literals copied after the last match, 4 for a long run
    if data[0] > 17:
        n, i = data[0] - 17, 1
        out += data[i:i + n]
        i, state = i + n, min(n, 4)
    while True:
        t, i = data[i], i + 1
        if t < 16 and state == 0:
            n = 3 + (t or more(15))
            out += data[i:i + n]
            i, state = i + n, 4
            continue
        if t >= 64:
            n, dist, tail = (t >> 5) + 1, (data[i] << 3) + (t >> 2 & 7) + 1, t & 3
            i += 1
        elif t >= 32:
            n = 2 + (t & 31 or more(31))
            v = data[i] | data[i + 1] << 8
            dist, tail, i = (v >> 2) + 1, v & 3, i + 2
        elif t >= 16:
            n = 2 + (t & 7 or more(7))
            v = data[i] | data[i + 1] << 8
            dist, tail, i = ((t & 8) << 11) + (v >> 2), v & 3, i + 2
            if not dist:
                break
            dist += 0x4000
        else:
            n = 3 if state == 4 else 2
            dist, tail = (data[i] << 2) + (t >> 2) + (0x801 if state == 4 else 1), t & 3
            i += 1
        copy(dist, n)
        out += data[i:i + tail]
        i, state = i + tail, tail
    if len(out) != size:
        raise ValueError(f"{len(out)} bytes, not {size}")
    return bytes(out)


def decompress(data, size, _lib=[]):
    if not _lib:
        name = ctypes.util.find_library("lzo2")
        _lib.append(ctypes.CDLL(name) if name else None)
    if not _lib[0]:
        return lzo1x(data, size)
    out, n = ctypes.create_string_buffer(size), ctypes.c_size_t(size)
    if _lib[0].lzo1x_decompress_safe(data, ctypes.c_size_t(len(data)), out, ctypes.byref(n), None) or n.value != size:
        raise ValueError("bad LZO data")
    return out.raw


def crc64(path, table=[]):
    """CreateCRC64NoCase (src/code/core/basic/crc.cpp)."""
    if not table:
        for i in range(256):
            for _ in range(8):
                i = i >> 1 ^ (0xD800000000000000 if i & 1 else 0)
            table.append(i)
    v = 0
    for c in path.lower().encode("latin1"):
        v = v >> 8 ^ table[(v ^ c) & 0xFF]
    return v


class Archive:
    """A .fat and its .dat."""

    def __init__(self, path):
        fat = Path(path).with_suffix(".fat").read_bytes()
        if fat[:4] != b"2TAF" or struct.unpack_from("<I", fat, 4)[0] != 9:
            raise ValueError(f"{path}: not a version 9 .fat")
        self.entries = {}
        for i in range(struct.unpack_from("<I", fat, 20)[0]):
            hi, lo, size, offset, packed = struct.unpack_from("<5I", fat, 24 + 20 * i)
            self.entries[hi << 32 | lo] = (size >> 2, size & 3, offset << 2 | packed >> 30, packed & 0x3FFFFFFF)
        self.dat = Path(path).with_suffix(".dat").open("rb")

    def read(self, path):
        size, method, offset, packed = self.entries[path if isinstance(path, int) else crc64(path)]
        self.dat.seek(offset)
        data = self.dat.read(packed)
        if method == 0:
            return data
        if method != 1:
            raise ValueError(f"compression {method}")
        return decompress(data, size)


def index(archive, part):
    """An index file: the variations of one part, as [(CRC-32 of the shader's name, number of the compiled file)]."""
    raw = archive.read(f"{OBJ}index.{part}")
    total, magic, version, size, content, children = struct.unpack_from("<6I", raw)
    if total != len(raw) or magic != 0x48454144 or version != 0xD0000:
        raise ValueError(f"index.{part}: not an index of version 13.0")
    at = 4 + size - content
    n = struct.unpack_from("<I", raw, at)[0]
    return [struct.unpack_from("<II", raw, at + 4 + 8 * i) for i in range(n)]


def object_path(number, part):
    """GetHashedName (18015A4E0)"""
    return f"{OBJ}h{number & 0x7F:02x}\\x{number:08x}.{part}"


def cstr(b, at):
    return b[at:b.index(0, at)].decode("latin1")


class Dxbc:
    def __init__(self, data):
        self.data = data
        self.magic, *_, self.size, n = struct.unpack_from("<4s4IIII", data)
        if self.magic != b"DXBC":
            raise ValueError("not a DXBC file")
        self.chunks = {}
        for at in struct.unpack_from(f"<{n}I", data, 32):
            tag, size = struct.unpack_from("<4sI", data, at)
            self.chunks[tag.decode()] = data[at + 8:at + 8 + size]
        self.code = self.chunks.get("SHDR") or self.chunks.get("SHEX") or b""
        version = struct.unpack_from("<I", self.code)[0] if self.code else 0
        self.stage, self.model = STAGE.get(version >> 16), f"{version >> 4 & 15}.{version & 15}"

    def resources(self):
        """RDEF: bindings [(name, kind, return type, dimension, samples or stride, slot, count, flags)] and
        constant buffers {name: (size, [(variable, offset, size, used, default)])}."""
        d = self.chunks.get("RDEF")
        if d is None:
            return [], {}
        ncb, cb, nbind, bind, target, flags, creator = struct.unpack_from("<7I", d)
        out, buffers = [], {}
        for i in range(nbind):
            name, kind, ret, dim, samples, slot, count, fl = struct.unpack_from("<8I", d, bind + 32 * i)
            out.append((cstr(d, name), INPUTS[kind], RETURNS.get(ret, ret), DIMS[dim], samples, slot, count, fl))
        stride = 40 if (target >> 8 & 0xFF) >= 5 else 24
        for i in range(ncb):
            name, nvar, var, size, fl, kind = struct.unpack_from("<6I", d, cb + 24 * i)
            vs = []
            for j in range(nvar):
                n, off, sz, f, typ, dflt = struct.unpack_from("<6I", d, var + stride * j)
                vs.append((cstr(d, n), off, sz, bool(f & 2), dflt))
            buffers[cstr(d, name)] = (size, vs)
        return out, buffers

    def signature(self, tag):
        d = self.chunks.get(tag)
        if not d:
            return []
        n = struct.unpack_from("<I", d)[0]
        return [(cstr(d, a), i, sv, ty, reg, mask) for a, i, sv, ty, reg, mask in
                (struct.unpack_from("<6I", d, 8 + 24 * k) for k in range(n))]

    def instructions(self):
        """(opcode, its tokens), declarations included."""
        c = struct.unpack(f"<{len(self.code) // 4}I", self.code)
        at, end = 2, c[1] if c else 0
        while at < end:
            op = c[at] & 0x7FF
            n = c[at + 1] if op == 53 else c[at] >> 24 & 0x7F
            if not n:
                raise ValueError(f"instruction of no length at {at}")
            yield op, c[at:at + n]
            at += n


class Families:
    """engine\\shaders\\fastinitdata.bin, version 5: the IDs of all variations and what their bits mean
    (CShaderHandlerManagerBase::LoadFastInitData 180162D10, CShaderFamily::LoadFrom 180172C30). Big-endian."""

    def __init__(self, data):
        at = 0

        def u(fmt):
            nonlocal at
            v = struct.unpack_from(">" + fmt, data, at)
            at += struct.calcsize(">" + fmt)
            return v if len(v) > 1 else v[0]

        def text():
            nonlocal at
            n = u("H")
            at += n
            return data[at - n:at].decode("latin1")

        if u("I") != 5:
            raise ValueError("fastinitdata.bin: not version 5")
        self.ids = [u("Q") for _ in range(u("I"))]
        self.families = []
        for _ in range(u("I")):
            f = {"name": text(), "path": text()}
            pc = ":PC" in f["name"]  # families written with the fields only PC has
            f["name"] = f["name"].split(":PC")[0]
            f["valid"], f["common"], f["used"], n = u("64Q"), u("Q"), u("I"), u("I")
            f["options"] = sorted((u("I"), text(), *u("Ii")) for _ in range(n))  # CRC-32, name, shift, largest value
            f["defines"] = [text() for _ in range(u("I"))]
            f["compiler"] = [text() for _ in range(3 + pc)]
            f["add"], f["remove"], f["csm"] = u("QQI")
            f["models"], f["stages"] = u("3Q"), [u("Q") for _ in range(2 + pc)]
            f["lods"], f["lod masks"], f["flags"] = u("I"), u("8Q"), u("4B" if pc else "6B")
            f["samplers"] = [u("2I") for _ in range(u("I"))]  # CRC-32 of the sampler's name and of its state's
            f["depends"], f["priority"] = [text() for _ in range(u("I"))], u("f")
            self.families.append(f)
        if data[at:] != b"AllOk":
            raise ValueError("fastinitdata.bin: no AllOk at the end")

    def values(self, shader):
        """(family, [(option, value or None, largest value)]), options in the order of their CRCs."""
        f, out = self.families[(shader & 0x1FF) - 1], []
        for _, option, shift, most in f["options"]:
            width = 1 if most <= 0 else (most + 2).bit_length()  # GetBitsNeeded
            v = shader >> shift & (1 << width) - 1
            if v:
                out.append((option, None if most == -1 else v - 1, most))
        return f, out

    def name(self, shader):
        """MakeShaderName (180151D90) as GetShaderHandlerFromCache calls it."""
        f, options = self.values(shader)
        return f["name"] + "".join(f"_{f['defines'].index(o) if o in f['defines'] else len(f['defines'])}"
                                   + ("" if v is None else f"-{v}of{m}") for o, v, m in options)


def names(directory):
    """Paths of the object files, from the .nfo when there is one, else by trying numbers."""
    nfo = Path(directory) / "shadersobj.nfo"
    if nfo.exists():
        return re.findall(r'Path="([^"]+)"', nfo.read_text("latin1"))
    have = Archive(Path(directory) / "shadersobj").entries
    return [p for part in PARTS for n in range(0x10000) if crc64(p := object_path(n, part)) in have]


def show(path, data):
    print(f"== {path}  {len(data)} bytes")
    if data[:4] != b"DXBC":
        print(data.decode("latin1"))
        return
    s = Dxbc(data)
    ops = [op for op, _ in s.instructions()]
    print(f"{s.stage}_{s.model.replace('.', '_')}  " + " ".join(f"{k}:{len(v)}" for k, v in s.chunks.items())
          + f"  {len(ops)} instructions")
    for tag in ("ISGN", "OSGN"):
        for name, i, sv, ty, reg, mask in s.signature(tag):
            print(f"  {tag}  {name}{i}  sv {sv}  type {ty}  reg {reg}  mask {mask & 15:X}  used {mask >> 8 & 15:X}")
    bindings, buffers = s.resources()
    for name, kind, ret, dim, samples, slot, count, fl in bindings:
        print(f"  {kind:<8} slot {slot:<3} x{count}  {name}  {ret} {dim if kind not in ('cbuffer', 'sampler') else ''}")
    for name, (size, variables) in buffers.items():
        print(f"  cbuffer {name}  {size} bytes")
        for v, off, sz, used, _ in variables:
            print(f"    {off:>5} {sz:>5} {'used' if used else '    '} {v}")


def stats(archive, paths):
    count, sizes, model = Counter(), Counter(), Counter()
    ops, have, chunks, dims, semantics = Counter(), Counter(), Counter(), Counter(), Counter()
    binding, layouts, most, samplers = defaultdict(set), defaultdict(set), Counter(), Counter()
    flags, sample_modes, digests = Counter(), Counter(), set()
    uses = Counter()
    for p in paths:
        part = p.rsplit(".", 1)[-1]
        if "\\index." in p or part not in PARTS:
            continue
        data = archive.read(p)
        count[part] += 1
        sizes[part] += len(data)
        if data[:4] != b"DXBC":
            continue
        digests.add(data[4:20])
        s = Dxbc(data)
        model[f"{s.stage}_{s.model}"] += 1
        chunks.update(s.chunks.keys())
        seen = Counter()
        for op, tokens in s.instructions():
            name = OPCODES[op] if op < len(OPCODES) else f"op{op}"
            seen[name] += 1
            if name == "dcl_globalFlags":
                flags[tokens[0] >> 11 & 0x1FFF] += 1
            if name == "dcl_sampler":
                sample_modes[["default", "comparison", "mono"][tokens[0] >> 11 & 15]] += 1
            if name == "customdata":
                seen[f"customdata class {tokens[0] >> 11}"] += 1
            if name in ("dcl_input_ps", "dcl_input_ps_siv"):
                seen[f"interpolation {tokens[0] >> 11 & 15}"] += 1
            if name == "dcl_constantbuffer" and tokens[0] >> 11 & 1:
                seen["dcl_constantbuffer dynamic"] += 1
        ops.update(seen)
        have.update(seen.keys())
        bindings, buffers = s.resources()
        per = Counter()
        for name, kind, ret, dim, samples, slot, n, fl in bindings:
            per[kind] += n
            binding[kind, name].add((s.stage, slot))
            uses[kind, name] += 1
            if kind != "cbuffer":
                dims[kind, dim, ret] += 1
            most[s.stage, kind, "slot"] = max(most[s.stage, kind, "slot"], slot + n - 1)
        for k, n in per.items():
            most[s.stage, k, "count"] = max(most[s.stage, k, "count"], n)
        for name, (size, variables) in buffers.items():
            layouts[name].add((size, tuple(v[:3] for v in variables)))
        for tag in ("ISGN", "OSGN"):
            semantics.update((s.stage, tag, n[0]) for n in s.signature(tag))
    print("files", dict(count), "bytes", dict(sizes), "distinct DXBC", len(digests))
    print("models", dict(model), "chunks", dict(chunks))
    print("global flags", dict(flags), "sampler modes", dict(sample_modes))
    print("most", {" ".join(k): v for k, v in sorted(most.items())})
    print("dimensions", {" ".join(map(str, k)).strip(): v for k, v in dims.most_common()})
    print("\nopcode: shaders that use it, times")
    for name, n in have.most_common():
        print(f"  {name:<28}{n:>7}{ops[name]:>10}")
    print("\nkind, name: shaders, slots")
    for (kind, name), n in uses.most_common():
        where = sorted(binding[kind, name])
        print(f"  {kind:<11} {name:<48}{n:>7}  " + " ".join(f"{a}{b}" for a, b in where[:12]) + (" ..." if len(where) > 12 else ""))
    print("\nconstant buffer: sizes, layouts")
    for name, ls in sorted(layouts.items(), key=lambda x: -len(x[1])):
        ss = sorted({x[0] for x in ls})
        print(f"  {name:<40} {ss[0]}..{ss[-1]} bytes, {len(ls)} layouts")
    print("\nsemantics", {" ".join(k): v for k, v in semantics.most_common()})


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "show", "get", "names", "stats"):
        sys.exit(__doc__)
    cmd, directory, *rest = sys.argv[1:]
    archive = Archive(Path(directory) / "shadersobj")
    if cmd == "list":
        for part in PARTS:
            if crc64(f"{OBJ}index.{part}") in archive.entries:
                for name, number in index(archive, part):
                    path = object_path(number, part)
                    print(f"{name:08X}\t{part}\t{path}\t{archive.entries[crc64(path)][0]}")
    elif cmd == "show":
        for p in names(directory):
            if any(w.lower() in p for w in rest):
                show(p, archive.read(p))
    elif cmd == "names":
        table = Families(Archive(Path(directory) / "common").read("engine\\shaders\\fastinitdata.bin"))
        found = {part: dict(index(archive, part)) for part in ("vso", "pso", "cso", "rs")}
        for shader in table.ids:
            f, options = table.values(shader)
            name = table.name(shader)
            line = f"{shader:016X}\t{name}\t" + " ".join(o if v is None else f"{o}={v}" for o, v, _ in options)
            if all(w.lower() in line.lower() for w in rest):
                key = zlib.crc32(name.encode("latin1"))
                print(line + "\t" + " ".join(f"{found[p][key]:08x}.{p}" for p in found if key in found[p]))
    elif cmd == "get":
        Path(rest[1]).write_bytes(archive.read(rest[0]))
    else:
        stats(archive, names(directory))


if __name__ == "__main__":
    main()
