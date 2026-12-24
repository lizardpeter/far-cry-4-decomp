"""StreamingDevice's queue and loop, and LZO_DecompressInPlace, whose decompressor is a model."""
import struct

LOCK, DEVICE = "@AdaptiveLock@Gear@@", "@StreamingDevice@@"
state = {}


def log(name, count, fn=lambda r: 0):
    def model(r):
        r.m.calls.append((name, *(r.m.canon(r.arg(i)) for i in range(count))))
        return fn(r)
    return model


def device(w, queued=(0, 0, 0)):
    va = w.alloc(bytes(0x1E8))
    w.u64(va + 0x138, 0xE100)
    for at in (0x140, 0x170):
        w.u64(va + at, va + at + 8)
    for i, n in enumerate(queued):
        w.write(va + 0x1A0 + 0x10 * i, w.vector([struct.pack("<Q", 0x1000 + k) for k in range(n)]))
    return va


def request(priority, queued):
    def setup(w):
        r = w.alloc(bytes(0x68))
        w.u8(r + 0x44, priority)
        return [device(w, queued), r]
    return setup


def loop(turns, quitting=0):
    def setup(w):
        state["turns"] = turns
        w.u8(w.va("?m_quitRequest@CThread@Nomad@@0_NC"), quitting)
        return [device(w)]
    return setup


def try_wait(r):
    n = sum(c[0] == "TryWait" for c in r.m.calls)
    r.m.calls.append(("TryWait", r.arg(0), r.arg(1)))
    return 0 if n + 1 >= state["turns"] else 0x102


def unpack(size, packed, result=0, written=None, buffered=False):
    def setup(w):
        state["lzo"] = result, size if written is None else written
        w.u64(w.va("lzoTempBuffer"), w.alloc(bytes(256)) if buffered else 0)
        w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), 1)
        w.u64(w.va("lzoCriticalSection"), w.va("lzoCriticalSection") + 8)
        block = w.alloc(b"\xAA" * 64 + bytes(range(1, packed + 1)))
        return [block, size, block + 64, packed]
    return setup


def lzo(r):
    """The decompressor: complements its input, and says how much it wrote."""
    result, written = state["lzo"]
    size = struct.unpack("<Q", r.read(r.arg(3), 8))[0]
    data = r.read(r.arg(0), r.arg(1))
    r.m.calls.append(("lzo", data, r.arg(2), size, r.arg(4)))
    r.write(r.arg(2), bytes(255 - b for b in data))
    r.write(r.arg(3), struct.pack("<Q", written))
    return result


IMPORTS = {"EnterCriticalSection": log("Enter", 1), "LeaveCriticalSection": log("Leave", 1), "WaitForSingleObject": try_wait}
BUFFER = {"?NMalloc@CMemMng@@SAPEAXKK@Z": log("NMalloc", 2, lambda r: r.alloc(256))}
CASES = [
    {"name": "?QueueRequest" + DEVICE + "QEAAXPEAVStreamingRequest@@@Z", "ret": "void", "imports": IMPORTS,
     "inputs": [request(p, q) for p in range(3) for q in ((0, 0, 0), (1, 2, 3))]},
    {"name": "?Run" + DEVICE + "UEAAXXZ", "ret": "void", "imports": IMPORTS,
     "inputs": [loop(1), loop(3), loop(2, quitting=1)],
     "fakes": {"?UpdateStreamingThread" + DEVICE + "AEAAXXZ": log("UpdateStreamingThread", 1),
               "?UpdateAudioStreams" + DEVICE + "AEAAXXZ": log("UpdateAudioStreams", 1),
               "?Sleep@System@Gear@@YAXK@Z": log("Sleep", 1)}},
    {"name": "?LZO_DecompressInPlace@@YA_NPEAXK0K@Z", "ret": "bool", "imports": IMPORTS, "fakes": {"lzo1x_decompress": lzo, **BUFFER},
     "inputs": [unpack(80, 20), unpack(80, 20, buffered=True), unpack(80, 20, result=-6), unpack(80, 20, written=79),
                unpack(80, 20, result=-5, written=10), unpack(5, 0)]},
]
