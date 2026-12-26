"""code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp"""
import random
import struct

rng = random.Random(1)
S = "CShaderLoadingStrategySynchronous"
A = "CShaderLoadingStrategyAsynchronous"
REQ = "PEAUSFileRequest@CShaderLoadingStrategy@@"
PATHS = ["engine\\shaders\\obj\\h%02X\\x%08X.%s" % (n & 127, n, e) for n, e in
         ((0x2CD, "pso"), (0x147, "vso"), (0x3441, "pso"), (0, "rs"), (0x20E5, "pso"), (0x707, "vso"), (0x81, "cso"))]


def blob(w, data=None, owned=None):
    owned = rng.random() < 0.6 if owned is None else owned
    n = rng.randrange(1, 40)
    p = (w.alloc(rng.randbytes(n)) if rng.random() < 0.8 or owned else 0) if data is None else data
    return w.alloc(struct.pack("<QIB3x", p, n if p else 0, owned))


def archive(ready, flag):
    def setup(w):
        p = w.alloc(struct.pack("<QB7s", w.va(f"??_7{S}Archive@@6B@"), ready, b"\xAB" * 7))
        return [p, flag]
    return setup


def destroy_sync(seed):
    def setup(w):
        rng.seed(seed)
        return [w.alloc(16), blob(w) if seed else 0, rng.randrange(2)]
    return setup


def file_model(size):
    """An IFile whose virtual functions are the archive's; reading fills the buffer with a pattern."""
    def setup(w, archive=True, found=True):
        manager = w.alloc(0xAC0)
        w.u64(w.va("?ms_instance@CNomadArchiveManager@@2PEAV1@EA"), manager)
        a = w.alloc(64)
        if archive:
            w.u64(manager + 0xAB0, a)
        # any vtable of functions that are faked: the asynchronous strategy's addresses serve
        table = w.alloc(b"".join(struct.pack("<Q", w.va(n)) for n in STAND_INS))
        w.u64(w.va(STATE), w.alloc(struct.pack("<QQ", table, size)) if found else 0)
        return [w.alloc(16), w.cstr(PATHS[size % len(PATHS)])]
    return setup


# functions nothing else here runs, standing in for a file's: destructor, GetHierarchyInfo, Read, Write, Seek, GetSize
STAND_INS = [f"?{n}@CShaderHandlerManager@@AEAAPEAVCCacheableData@CShaderCache@@AEBVCDataBlob@@@Z" for n in
             ("OnVertexShaderPartLoaded", "OnPixelShaderPartLoaded", "OnComputeShaderPartLoaded",
              "OnGeometryShaderPartLoaded", "OnHullShaderPartLoaded", "OnDomainShaderPartLoaded")]
STATE = "?s_kfFrequency@CHighPerfTimer@@2_KB"  # holds the file that FileOpen gives


def file_read(r):
    n = r.arg(2) & 0xFFFFFFFF
    r.write(r.arg(1), bytes((7 * i + n) & 0xFF for i in range(n)))
    return n


FILE = {STAND_INS[0]: lambda r: 0, STAND_INS[2]: file_read, STAND_INS[5]: lambda r: r.m.u64(r.arg(0) + 8) | 5 << 32,
        "?FileOpen@CNomadArchive@@IEAAPEAVIFile@@AEBVCPathID@@_N@Z": lambda r: r.m.u64(r.m.vas[STATE][0])}


def loader(size, **kw):
    inner = file_model(size)

    def setup(w):
        manager(w)
        return inner(w, **kw)
    return setup


def manager(w):
    """CPathID needs a file manager to format paths; the paths here are formatted already."""
    w.u64(w.va("?ms_instance@CFileManager@@1PEAV1@EA"), w.alloc(64))


def format_path(r):
    r.write(r.arg(2), r.cstr(1) + b"\0")
    return 0


FORMAT = {"?FormatPath@CFileManager@@QEBAXPEBDPEADH@Z": format_path}


def crc64(path):
    v = 0
    for c in path.lower().encode():
        v ^= c
        for _ in range(8):
            v = v >> 1 ^ (0xD800000000000000 if v & 1 else 0)
    return v


def tree(w, strategy, items):
    """The strategy's map of path to request, as a balanced tree (all nodes black: only shape and order matter here)."""
    head = strategy + 8
    items = sorted(items)

    def build(lo, hi, parent):
        if lo >= hi:
            return 0
        mid = (lo + hi) // 2
        node = w.alloc(0x30)
        w.write(node + 0x20, struct.pack("<QQ", *items[mid]))
        left, right = build(lo, mid, node), build(mid + 1, hi, node)
        w.write(node, struct.pack("<QQQI", left, right, parent, 1))
        nodes.append((items[mid][0], node))
        return node
    nodes = []
    root = build(0, len(items), head)
    nodes.sort()
    ends = (nodes[0][1], nodes[-1][1]) if nodes else (head, head)
    w.write(head, struct.pack("<QQQQI", *ends, root, 0, len(items)))


def asynchronous(w, count):
    s = w.alloc(0x38)
    w.u64(s, w.va(f"??_7{A}@@6B@"))
    requests = [blob(w) for _ in range(count)]
    tree(w, s, [(crc64(p) if i < len(PATHS) else rng.getrandbits(64), r)
                for i, (p, r) in enumerate(zip(PATHS + [""] * count, requests))])
    return s, requests


def destroy_async(seed):
    def setup(w):
        rng.seed(seed)
        s, requests = asynchronous(w, rng.choice((0, 1, 3, 3, 7, 7, 15)))
        which = rng.choice([0, blob(w)] + requests * 4)
        return [s, which, rng.randrange(2)]
    return setup


def load_async(seed):
    def setup(w):
        rng.seed(seed)
        manager(w)
        s, _ = asynchronous(w, rng.choice((0, 1, 3, 4, 7)))
        w.u8(w.va(f"?s_lowPriorityLoading@{A}@@0_NA"), rng.randrange(2))
        w.u64(w.va("?m_pInstance@StreamingManager@@0PEAV1@EA"), w.alloc(16))
        w.u64(w.va(STATE), rng.choice((0, 1, 1)))
        return [s, w.cstr(rng.choice(PATHS))]
    return setup


def request_streaming(r):
    """What was asked for, kept: bytes 0x1C.. of the request, except the padding none has."""
    r.m.calls.append(("request", r.read(r.arg(1) + 0x1C, 0xC), r.read(r.arg(1) + 0x30, 0x18)))
    return r.arg(1) * (r.m.u64(r.m.vas[STATE][0]) & 1)


def stream_done(seed):
    def setup(w):
        rng.seed(seed)
        w.u32(w.va(f"?m_numActiveRequests@{A}@@0IA"), rng.randrange(5))
        sr = w.alloc(rng.randbytes(0x48))
        w.u64(sr + 0x30, blob(w, 0, False))
        return [sr]
    return setup


def destruct(seed):
    def setup(w):
        rng.seed(seed)
        return [asynchronous(w, rng.choice((0, 1, 2, 5, 9)))[0]]
    return setup


CASES = [
    {"name": f"??_G{S}Archive@@UEAAPEAXI@Z", "ret": "ptr",
     "inputs": [archive(ready, flag) for ready in (False, True) for flag in (0, 1)]},
    {"name": f"?IsReady@{S}@@UEAA_N{REQ}@Z", "ret": "bool", "inputs": [[0, 0], [0, 1], [0, 1 << 32]]},
    {"name": f"?DestroyRequest@{S}@@UEAAX{REQ}_N@Z", "ret": "void", "inputs": [destroy_sync(i) for i in range(40)]},
    {"name": f"?LoadFile@{S}Archive@@UEAA{REQ}PEBD@Z", "ret": "ptr", "fakes": {**FILE, **FORMAT},
     "observe": {**{n: 1 for n in STAND_INS}, STAND_INS[0]: 2, STAND_INS[2]: 3},
     "inputs": [loader(n) for n in (0, 1, 2, 16, 9036)] + [loader(9, archive=False), loader(9, found=False)]},
    {"name": f"??1{A}@@UEAA@XZ", "ret": "void", "inputs": [destruct(i) for i in range(30)]},
    {"name": f"?LoadFile@{A}@@UEAA{REQ}PEBD@Z", "ret": "ptr", "inputs": [load_async(i) for i in range(80)],
     "fakes": {"?RequestStreaming@StreamingManager@@QEAAPEBVStreamingRequest@@AEBV2@@Z": request_streaming, **FORMAT}},
    {"name": f"?StreamingCallback@{A}@@CAXAEBVStreamingRequest@@@Z", "ret": "void",
     "inputs": [stream_done(i) for i in range(10)]},
    {"name": f"?IsReady@{A}@@UEAA_N{REQ}@Z", "ret": "bool",
     "inputs": [[0, 0], lambda w: [0, w.alloc(16)], lambda w: [0, w.alloc(struct.pack("<QQ", 0x1234, 9))]]},
    {"name": f"?DestroyRequest@{A}@@UEAAX{REQ}_N@Z", "ret": "void", "inputs": [destroy_async(i) for i in range(150)]},
]
