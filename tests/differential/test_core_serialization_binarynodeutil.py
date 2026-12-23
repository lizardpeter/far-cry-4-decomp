"""code/core/serialization/binarynodeutil.cpp"""
import struct

from serialization_common import FILE, ndfile, packed, rng_for

U, N = "@CBinaryNodeUtils@@SA_NPEAVIFile@@", "@binarynodeutils@@"
SIZES = [0, 1, 0x7F, 0xFD, 0xFE, 0xFF, 0x100, 0x12345678, 0xFFFFFFFF]
POINTER = lambda w, v: w.alloc(struct.pack("<Q", v))  # noqa: E731


def writes(value, fail):
    return lambda w: [ndfile(w, fail=fail), value]


def debug_string(length):
    return struct.pack("<II", 0xCAFE, length) + rng_for(length).randbytes(length) + b"next"


STRINGS = [struct.pack("<II", 5, n) + s + b"more" for s in (b"Entity", b"", b"a\0b") for n in [len(s)]]
STRINGS += [debug_string(n) for n in (1, 300, 511, 512, 513, 2000)]


def file_id(data, debug, fail):
    return lambda w: [ndfile(w, data, fail), w.alloc(b"\xCD" * 12 + bytes(4)), debug]


def memory_id(data, debug):
    return lambda w: [POINTER(w, w.alloc(data)), w.alloc(8), debug]


# An attribute's size and content after 0x400 bytes that a reference can point into.
def attribute(kind, seed):
    rng = rng_for(seed)
    first = rng.choice((0, 3, 0xFD, 0xFE, 0x180))
    before = rng.randbytes(20) + packed(first) + rng.randbytes(first)
    size = rng.choice((0, 1, 8, 0xFD))
    here = {"byte": bytes([size]) + rng.randbytes(size),
            "long": b"\xff" + struct.pack("<I", 0x150) + rng.randbytes(0x150),
            "reference": b"\xfe" + struct.pack("<I", len(before) - 20)}[kind]
    return lambda w: [POINTER(w, w.alloc(before + here + b"tail") + len(before)), w.alloc(b"\xCD" * 8)]


def attributes(seed):
    """A node's attributes with the cache at any position."""
    rng = rng_for(seed)
    n = rng.choice((0, 1, 2, 5, 9, 0x101))
    out, at, where = bytearray(packed(n)), [], None
    for i in range(n):
        at.append(len(out))
        out += struct.pack("<I", i)
        if where is not None and rng.random() < 0.3:
            out += b"\xfe" + struct.pack("<I", len(out) - where)
            continue
        where = len(out)
        size = rng.choice((0, 4, 9, 0xFD, 0xFE, 0x140))
        out += packed(size) + rng.randbytes(size)
    at.append(len(out))
    cached = rng.randrange(n + 1)
    key = rng.randrange(n + 1) if rng.random() < 0.9 else 0xFFFFFFFF

    def setup(w):
        base = w.alloc(bytes(out))
        return [w.alloc(struct.pack("<Q", key)), w.alloc(b"\xCD" * 8), w.alloc(struct.pack("<Q", n - cached)),
                POINTER(w, base + at[cached]), base]
    return setup


CASES = [
    {"name": f"?WriteEscapeCode{U}K@Z", "ret": "bool", "fakes": FILE,
     "inputs": [writes(v, f) for v in SIZES for f in range(4)]},
    {"name": f"?WritePackedSize{U}K@Z", "ret": "bool", "fakes": FILE,
     "inputs": [writes(v, f) for v in SIZES for f in range(4)]},
    {"name": f"?ReadSerializationID{U}AEAVCSerializationID@@_N@Z", "ret": "bool", "fakes": FILE,
     "inputs": [file_id(s, d, f) for s in STRINGS for d in (0, 1) for f in range(5)]},
    {"name": f"?ReadSerializationID{N}YAXAEAPEBCAEAVCStringID@@_N@Z", "ret": "void",
     "inputs": [memory_id(s, d) for s in STRINGS for d in (0, 1)]},
    {"name": f"?SkipAttributeSizeAndContent{N}YAPEBCAEAPEBCAEAK@Z", "ret": "ptr",
     "inputs": [attribute(k, i) for k in ("byte", "long", "reference") for i in range(15)]},
    {"name": f"?GetAttributeData{N}YAPEBCAEBVCStringID@@AEAK1AEAPEBCPEBC@Z", "ret": "ptr",
     "inputs": [attributes(i) for i in range(400)]},
]

