"""code/core/file/chunkfile.cpp"""
import random
import struct

rng = random.Random(5)
CASES = []
HEADERS = [bytes(rng.randrange(256) for _ in range(20)) for _ in range(4)]


def writer(chunks, used=None, room=0, little=0):
    """A CChunkWriter with `chunks` open, one in the other."""
    used = 24 * chunks if used is None else used

    def make(w):
        size = max(used + room, 1)
        data = w.alloc((b"".join(HEADERS) * 9)[:used] + bytes(size - used))
        stack = [24 * i for i in range(chunks)] + [0x77] * (10 - chunks)
        return w.alloc(struct.pack("<IB3xQII10II", 0x100, little, data, used, size, *stack, chunks) + bytes(4))
    return make


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs})


WRITERS = [writer(c, r2, room, little) for c in (0, 1, 2, 5) for r2 in (None, 160) for room in (0, 19, 20, 200) for little in (0, 1)]
case("??0CChunkWriter@@QEAA@I_NI@Z", "ptr", [[b"\xCD" * 0x48, n, le, at] for n in (0, 1, 4096) for le in (0, 1) for at in (0, 77)])
case("??1CChunkWriter@@QEAA@XZ", "void", [(lambda w, m=m: [m(w)]) for m in WRITERS[:4]])
case("?OpenChunk@CChunkWriter@@QEAAXII@Z", "void", [(lambda w, m=m: [m(w), 0x11223344, 5]) for m in WRITERS])
case("?AddChunkData@CChunkWriter@@QEAAXPEBXI@Z", "void",
     [(lambda w, m=m, n=n: [m(w), w.alloc(b"content!" * 60), n]) for m in WRITERS for n in (0, 1, 20, 200, 401)])
case("?GrowData@CChunkWriter@@AEAAII@Z", "u32", [(lambda w, m=m, n=n: [m(w), n]) for m in WRITERS for n in (0, 1, 20, 200, 401)])
case("?CloseChunk@CChunkWriter@@QEAAXXZ", "void", [(lambda w, m=m: [m(w)]) for m in WRITERS if m(type("", (), {
    "alloc": lambda self, d: 0})()) == 0])
case("??0CChunkReader_B2L@@QEAA@PEBX@Z", "ptr",
     [[b"\xCD" * 0x28, h] for h in HEADERS + [struct.pack(">5I", 1, 2, 120, 100, 0), struct.pack(">5I", 1, 2, 20, 0, 3)]])
