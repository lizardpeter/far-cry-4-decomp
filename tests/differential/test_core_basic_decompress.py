"""code/core/basic/decompress.cpp: the unpackers' frames, over the original's zlib and lzo."""
import random
import struct
import zlib

from filefixtures import CRT_HEAP, LOCKS, lzo

rng = random.Random(21)
CASES = []
TEMP = "lzoTempBuffer"


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def text(n):
    return bytes(rng.choice(b"abcdefgh \n") for _ in range(n))


def deflate(data):
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    return c.compress(data) + c.flush()


def edge(data, segment, raw=(), tail=0, at=0, count=None, to=0):
    """Edge zlib. raw: segments stored as they are; tail: bytes left unpacked at the end; at, to: the addresses modulo 16 of
    the input and the output."""
    body, parts = data[:len(data) - tail], []
    parts = [body[i:i + segment] for i in range(0, len(body), segment)]
    packed = [p if i in raw else deflate(p) for i, p in enumerate(parts)]
    sizes = [0 if i in raw else len(p) for i, p in enumerate(packed)]
    head = [len(parts) if count is None else count, segment // 16 - 1, *sizes[:6]]
    out = struct.pack("<8H", *(head + [0] * 8)[:8])
    written = 0
    for i, p in enumerate(packed):
        if i >= 6 and (i - 6) % 8 == 0:
            out += struct.pack("<8H", *(sizes[i:i + 8] + [0] * 8)[:8])
        out += p
        written += len(parts[i])
        while (len(out) + at) % 16 != (written + to) % 16:
            out += b"\xAA"
    return out + data[len(body):]


def unpacking(size, packed, margin, apart):
    """apart: 0 in place, the packed bytes at the end; 1 behind the output, 2 in front of it."""
    def setup(w):
        room = max(size, len(packed)) + margin
        room += -room % 16
        before = w.alloc(packed + bytes(16)) if apart == 2 else 0
        block = w.alloc(b"\xEE" * (room + 64))
        src = before or (w.alloc(packed + bytes(16)) if apart else block + room - len(packed) & ~15)
        w.write(src, packed)
        return block, src
    return setup


TEXTS = [text(n) for n in (0, 1, 15, 16, 17, 100, 256, 1000, 3000)]
FORMS = []
for d in TEXTS:
    for segment in (16, 64, 256, 0x10000):
        if len(d) // segment > 40:
            continue
        FORMS += [(d, edge(d, segment, raw)) for raw in ((), (0,), range(1, 99, 2), range(99))]
        FORMS += [(d, edge(d, segment, (), t)) for t in (1, 7) if t < len(d)]
BROKEN = [(TEXTS[5], b"short"), (TEXTS[5], struct.pack("<8H", 1, 0x1000, *[1] * 6)), (TEXTS[5], struct.pack("<8H", 0, 0, *[1] * 6)),
          (b"", struct.pack("<8H", 0, 0, *[1] * 6)), (TEXTS[7], edge(TEXTS[7], 64)[:300]), (TEXTS[7], edge(TEXTS[7], 64)[:16]),
          (TEXTS[6], edge(TEXTS[6], 256) + b"more"), (TEXTS[6][:200], edge(TEXTS[6], 256)), (TEXTS[6][:100], edge(TEXTS[6], 64)),
          (TEXTS[6] + b"x" * 9, edge(TEXTS[6], 256)), (TEXTS[6], edge(TEXTS[6], 256, count=2)), (TEXTS[7], edge(TEXTS[7], 64)[:16] + b"\xFF" * 900)]


def edge_call(d, p, apart, margin, fn):
    place = unpacking(len(d), p, margin, apart)

    def setup(w):
        block, src = place(w)
        return fn(w, block, src)
    return setup


case("?DecompressEdgeZlib@@YAHPEAXAEAIPEBXI0@Z", "u32",
     [edge_call(d, p, apart, 32, lambda w, b, s, d=d, p=p: [b, w.alloc(struct.pack("<I", len(d))), s, len(p), w.alloc(0x10000)])
      for d, p in FORMS + BROKEN for apart in (0, 1, 2)], imports=CRT_HEAP)
case("?EdgeZlib_DecompressInPlace@@YA_NPEAXK0K@Z", "bool",
     [edge_call(d, p, apart, 32, lambda w, b, s, d=d, p=p: [b, len(d), s, len(p)]) for d, p in FORMS[::5] + BROKEN for apart in (0, 1)],
     imports=CRT_HEAP)


def lzo_input(d, size, have):
    def setup(w):
        p = lzo(d)
        block = w.alloc(b"\xEE" * 300)
        w.write(block + 300 - len(p), p)
        w.u64(w.va(TEMP), w.alloc(400) if have else 0)
        return [block, size, block + 300 - len(p), len(p)]
    return setup


def big(r):
    """The buffer of 64 MB doesn't fit the test's heap: as much of it as is used."""
    r.m.calls.append(("NMalloc", r.arg(0) & 0xFFFFFFFF, r.arg(1) & 0xFFFFFFFF))
    return r.alloc(400)


case("?LZO_DecompressInPlace@@YA_NPEAXK0K@Z", "bool",
     [lzo_input(d, len(d) + more, have) for d in (text(4), text(30), text(230)) for more in (0, 1, -1, 5) for have in (0, 1)],
     fakes={"?NMalloc@CMemMng@@SAPEAXKK@Z": big}, observe=LOCKS)
