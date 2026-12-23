"""code/core/strings/pathid.cpp"""
import random
import struct

rng = random.Random(4)
FILE_MANAGER, EXTENSIONS = "?ms_instance@CFileManager@@1PEAV1@EA", "?ms_instance@CExtensionConfig@@1PEAV1@EA"
PATHS = [None, b"", b"a", b"Graphics\\Characters\\Ajay.xbt", b"/worlds//fcc_main/./generated/x.xml", b"C:\\a\\..\\b.TGA",
         b"sound/x.wav", b".tga", b"no_extension", b"dir.tga/file", b"x" * 250 + b".tga", b"\xe9t\xe9\\\xc0.DDS"]
PATHS += [bytes(rng.choice(b"abcXYZ01._/\\- ") for _ in range(rng.randrange(1, 90))) for _ in range(60)]


def world(w, configured):
    w.u64(w.va(FILE_MANAGER), w.alloc(0x100))
    if not configured:
        return
    infos = [w.alloc(0)]
    rows = b""
    for sources, target in (((".tga", ".dds"), ".xbt"), ((".fbx",), ".xbg"), ((".wav",), None)):
        ext = w.vector([struct.pack("<Q", w.string(s)) for s in sources])
        rows += struct.pack("<QQ", 0, w.string("Class")) + ext + struct.pack("<Q", w.string(target)) + bytes(16)
    data = w.alloc(rows)
    config = w.alloc(0x20)
    w.write(config + 8, struct.pack("<QII", data, 3, 3 << 6))
    w.u64(w.va(EXTENSIONS), config)
    del infos


def make(path, configured, *rest):
    def setup(w):
        world(w, configured)
        # room to grow: the extension is replaced in place, in the caller's buffer when the path isn't formatted
        text = 0 if path is None else w.alloc(path + bytes(16))
        return [w.alloc(8), text, *rest]
    return setup


def value(*v):
    return lambda w: [w.alloc(struct.pack("<Q", v[0]) if v else b"\xCD" * 8)]


def log(v):
    return lambda w: [w.alloc(struct.pack("<Q", v)), w.alloc(8)]


# Without eNoPathFormat a null path is formatted: the original skips that, then the extension lookup reads it.
BOTH = [make(p, c) for p in PATHS for c in (False, True) if p is not None or not c]
FORMATS = [make(p, c, f) for p in PATHS for c in (False, True) for f in (0, 1, 2, 3, 0xFFFF)
           if p is not None or not c or f & 2]
IDS = [0, 1, ~0 & 2**64 - 1, 10**19] + [rng.getrandbits(64) for _ in range(60)]

CASES = [
    {"name": "?SetContentPrivate@CPathID@@AEAAXPEBDW4EFormat@1@@Z", "ret": "void", "inputs": FORMATS},
    {"name": "?SetContent@CPathID@@QEAAXPEBD@Z", "ret": "void", "inputs": BOTH},
    {"name": "??0CPathID@@QEAA@PEBD@Z", "ret": "ptr", "inputs": BOTH},
    {"name": "??0CPathID@@QEAA@PEBDW4EFormat@0@@Z", "ret": "ptr", "inputs": FORMATS},
    {"name": "??0CPathID@@QEAA@XZ", "ret": "ptr", "inputs": [value()]},
    {"name": "??0CPathID@@QEAA@_K@Z", "ret": "ptr", "inputs": [
        (lambda w, v=v: [w.alloc(8), v]) for v in IDS]},
    {"name": "?LogStr@CPathID@@QEBA?AV?$ndStringBase@D@@XZ", "ret": "ptr", "inputs": [log(v) for v in IDS]},
]
