"""code/core/strings/extensionconfig.cpp"""
import struct

SETS = [[], [((".tga", ".dds"), ".xbt")], [((), ".q"), ((".a", None, ".B"), ".b"), ((".a", ".tar.gz", "."), ".c"), ((".lib.xml",), None)]]
SOURCES = [None, b"", b"x", b"x.", b"dir\\x.tga", b"x.TGA", b"x.dds", b"x.a", b"x.b", b"x.B", b"x.tar.gz", b"x.gz", b"dir.a\\y",
           b"y.lib.xml", b"y.xml", b"y.tg", b"y.tgaa"]


def config(w, rows):
    data = b"".join(struct.pack("<QQ", 1, 0) + w.vector([struct.pack("<Q", w.string(s)) for s in sources])
                    + struct.pack("<Q", w.string(target)) + bytes(16) for sources, target in rows)
    return w.alloc(struct.pack("<QQII", 0, w.alloc(data) if rows else 0, len(rows), len(rows) << 6))


def load(r):
    r.m.calls.append(("LoadFromXML", r.arg(0), bytes(r.read(r.arg(0) + 8, 16)), r.cstr(1)))
    return 0


CASES = [
    {"name": "?GetInfoFromSource@CExtensionConfig@@QEAAPEBUSConfigInfo@1@PEBD@Z", "ret": "ptr",
     "inputs": [(lambda w, s=s, c=c: [config(w, c), w.cstr(s) if s is not None else 0]) for c in SETS for s in SOURCES]},
    {"name": "??0CExtensionConfig@@IEAA@XZ", "ret": "ptr", "inputs": [lambda w: [w.alloc(b"\xCD" * 0x18)]],
     "fakes": {"?LoadFromXML@CExtensionConfig@@IEAAXPEBD@Z": load}},
]
