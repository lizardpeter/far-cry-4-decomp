"""P0153–P0155. Compare the complete outputs, including empty bounds, against the PC prototype."""
import random
import struct

rng = random.Random(1819)


def compare(items):
    def check(call):
        for i, args in enumerate(items):
            expected = call(args, original=True), call.heap
            actual = call(args), call.heap
            assert actual == expected, f"return value or output bytes differ at input {i}"
    return check


def merge(count, alias=None):
    # CJobStreams packs the counts in five-bit fields, followed by the stream
    # addresses and a raw parameter whose upper four bytes are unused.
    data = [rng.randbytes(32768) for _ in range(count + 1)]

    def setup(w):
        inputs = [w.alloc(block) for block in data[:count]]
        depth = inputs[alias] if alias is not None else w.alloc(data[-1])
        values = inputs + [depth, w.alloc(2048), w.alloc(2048), count | (0xCCCCCCCC << 32)]
        streams = w.alloc(struct.pack("<Q" + "Q" * len(values), count | 3 << 15 | 1 << 20, *values))
        return [w.alloc(struct.pack("<Q", streams))]
    return setup


def floats(n):
    return struct.pack(f"<{n}f", *(rng.choice([rng.uniform(-100, 100), -0.0, 0.0, rng.uniform(-2, 2)]) for _ in range(n)))


def strided(count, stride):
    data = floats(max(1, count) * abs(stride) // 4 + 3)

    def setup(w):
        base = w.alloc(data)
        return [base + (count - 1) * max(0, -stride), count, stride, w.alloc(32)]
    return setup


sizes = [0, 1, 2, 7, 8, 31, 32, 33, 63, 64, 65, 127, 128, 129, 257]
vectors = [[floats(n * 4) if n else 0, n, bytes(32)] for n in sizes]
points = [strided(n, stride) for n in sizes for stride in (0, 12, 16, 20, 32, -12) if n or stride >= 0]
matrices = [[floats(6), floats(16)] for _ in range(192)]
unit = struct.pack("<6f", -1, -1, -1, 1, 1, 1)
spheres = [(unit, struct.pack("<3f", x, y, z), r) for x, y, z in
           [(0, 0, 0), (1, 1, 1), (2, 0, 0), (-2, -2, -2), (1.5, 1.5, 0)] for r in (-1, 0, 0.5, 1, 2)]
spheres += [(floats(6), floats(3), rng.uniform(-2, 20)) for _ in range(128)]

CASES = [
    {"name": "?OcclusionBufferMerge@@YAXAEAVStreamSplitter@@@Z", "ret": "void",
     "check": compare([merge(0), merge(1), merge(2), merge(2, 0), merge(2, 1), merge(4)])},
    {"name": "?calcAabb@hkAabbUtil@@SAXPEBVhkVector4@@HAEAVhkAabb@@@Z", "ret": "void", "check": compare(vectors)},
    {"name": "?calcAabb@hkAabbUtil@@SAXPEBMHHAEAVhkAabb@@@Z", "ret": "void", "check": compare(points)},
    {"name": "?Transform@CAABBox@@QEAAXAEBU?$Matrix44_tpl@M@@@Z", "ret": "void", "check": compare(matrices)},
    {"name": "?TransformTo@CAABBox@@QEBAXAEBU?$Matrix44_tpl@M@@AEAV1@@Z", "ret": "void",
     "check": compare([args + [bytes(24)] for args in matrices])},
    {"name": "?IsOverlapSphereBounds@CAABBox@@QEBA_NAEBV?$ndVec_tpl@M$02@@M@Z", "ret": "bool",
     "check": compare([[box, p, ("f", r)] for box, p, r in spheres])},
    {"name": "?Sphere_AABB@Overlap@@YA_NAEBUCSphere@@AEBVCAABBox@@@Z", "ret": "bool",
     "check": compare([[p + struct.pack("<f", r), box] for box, p, r in spheres])},
]
