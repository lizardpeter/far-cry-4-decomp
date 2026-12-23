"""code/graphicstoolbox/shadercache/shadercache.cpp"""
import random
import re
import struct

rng = random.Random(2)
C = "CShaderCache"
VEC = "V?$ndVector@U%s@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
INDEX = {n: f"USHashIndex@?$CIndex@$0{n - 1}@{C}@@" for n in (1, 2)}
HASHED = f"USHashData@?$CIndex@$00@{C}@@"
STRATEGY = "CShaderLoadingStrategyAsynchronous"
REQ = "PEAUSFileRequest@CShaderLoadingStrategy@@"
LOAD, READY, DESTROY = (f"?LoadFile@{STRATEGY}@@UEAA{REQ}PEBD@Z", f"?IsReady@{STRATEGY}@@UEAA_N{REQ}@Z",
                        f"?DestroyRequest@{STRATEGY}@@UEAAX{REQ}_N@Z")
TIME = "?GetTimeValue@CHighPerfTimer@@SA_KXZ"
FREQUENCY = "?s_kfFrequency@CHighPerfTimer@@2_KB"
CLOCK, STEP = f"?m_numActiveRequests@{STRATEGY}@@0IA", f"?s_lowPriorityLoading@{STRATEGY}@@0_NA"  # a place for the clock
TESTED = "?m_pInstance@StreamingManager@@0PEAV1@EA"  # and for the cache under test
# functions that nothing here runs: stand-ins for callbacks and virtual functions
A, B, D, E = (f"?On{n}PartLoaded@CShaderHandlerManager@@AEAAPEAVCCacheableData@CShaderCache@@AEBVCDataBlob@@@Z"
              for n in ("VertexShader", "PixelShader", "ComputeShader", "GeometryShader"))
MASK = (1 << 63) - 1


def index(w, banks, count, first=0):
    """A CIndex: sorted names with a number per bank, and data for some of the numbers. Returns (bytes, names, numbers)."""
    names = sorted(rng.sample(range(1, 5000), count)) if rng.random() < 0.9 else \
        sorted(rng.sample((0, 1, 2, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF), min(count, 7)))
    numbers = [[rng.randrange(1, max(count, 2)) + 0x100 for _ in range(banks)] for _ in names]
    out = w.vector([struct.pack(f"<{1 + banks}I", n, *v) for n, v in zip(names, numbers)],
                   len(names) + rng.choice((0, 0, 3)))
    for bank in range(banks):
        have = sorted({v[bank] for v in numbers if rng.random() < 0.6})
        out += w.vector([struct.pack("<QQ", h, cacheable(w) if rng.random() < 0.9 else 0) for h in have],
                        len(have) + rng.choice((0, 0, 2)))
    return out, names, numbers


def cacheable(w):
    return w.alloc(struct.pack("<QQ", table(w, A), rng.getrandbits(40)))


def table(w, *names):
    return w.alloc(b"".join(struct.pack("<Q", w.va(n)) for n in names))


def some(names):
    return rng.choice([*names * 3, 0, 1, 4999, 0x80000000, 0xFFFFFFFF, rng.randrange(5000)])


def on_index(banks, fn):
    """An index and the arguments `fn(world, names, numbers)` gives."""
    def make(seed):
        def setup(w):
            rng.seed(seed)
            raw, names, numbers = index(w, banks, rng.choice((0, 1, 2, 3, 10, 40)))
            return [w.alloc(raw), *fn(w, names, numbers)]
        return setup
    return [make(i) for i in range(120)]


def name_arg(w, names):
    return w.alloc(struct.pack("<I", some(names)))


def sort_fake(size, used):
    """std::sort, after which bytes that the original leaves uninitialised are cleared: `used` lists the others."""
    def fake(r):
        first, last = r.arg(0), r.arg(1)
        assert r.arg(2) == (last - first) // size
        items = [r.read(first + size * i, size) for i in range((last - first) // size)]
        items = [bytes(b if i in used else 0 for i, b in enumerate(x)) for x in items]
        r.write(first, b"".join(sorted(items, key=lambda x: int.from_bytes(x[:4], "little"))))
        return 0
    return fake


SORT = "??$_Sort@PEA{0}_J@std@@YAXPEA{0}0_J@Z"
SORTS = {SORT.format(INDEX[1]): sort_fake(8, range(8)), SORT.format(HASHED): sort_fake(16, (*range(4), *range(8, 16))),
         SORT.format(HASHED.replace("$00", "$01")): sort_fake(16, (*range(4), *range(8, 16)))}


def sort2(*banks):
    used = [*range(4), *(4 + 4 * b + i for b in banks for i in range(4))]
    return {**SORTS, SORT.format(INDEX[2]): sort_fake(12, used)}


def index_file(w, kind):
    """An index file as in the archive, or one that is wrong somewhere; returns a CDataBlob and the byte order flag."""
    swap = rng.random() < 0.4
    e = ">" if swap else "<"
    count = rng.choice((0, 1, 2, 9, 30))
    extra = rng.choice((0, 0, 8))  # a longer header
    body = struct.pack(e + "I", count) + b"".join(struct.pack(e + "II", rng.randrange(60), rng.randrange(1, 99999))
                                                 for _ in range(count))
    chunk = struct.pack(e + "5I", 0x48454144, 0xD0000 if kind != "version" else rng.choice((0xC0000, 0xD0001)),
                        20 + extra + len(body), len(body), 0) + bytes(extra) + body
    size = 4 + len(chunk) + (rng.choice((-1, 1, 1 << 24)) if kind == "size" else 0)
    raw = struct.pack(e + "I", size) + chunk
    n = 0 if kind == "empty" else len(raw)
    return w.alloc(struct.pack("<QIB3x", w.alloc(raw), n, 0)), swap


def load_index(banks, bank):
    def make(seed):
        def setup(w):
            rng.seed(seed)
            blob, swap = index_file(w, rng.choice(("good",) * 6 + ("version", "size", "empty")))
            filled = rng.random() < 0.5
            raw = index(w, banks, rng.choice((1, 5, 20)))[0] if filled else bytes(16 * (1 + banks))
            return [w.alloc(raw), blob, swap, bank]
        return setup
    return [make(i) for i in range(150)]


def printf(r):
    """ndStringUtils::printf for the formats used here."""
    n, args = iter((r.arg(2), r.arg(3))), []
    for spec in re.findall(rb"%[0-9]*(?:ll)?[Xs]", r.cstr(1)):
        v = next(n)
        args.append(r.m.cstr(v) if spec.endswith(b"s") else v if b"ll" in spec else v & 0xFFFFFFFF)
    s = r.cstr(1).replace(b"ll", b"") % tuple(args)
    p = r.alloc(24 + len(s) + 1)
    r.write(p, struct.pack("<QQQ", 1, len(s), len(s) + 1) + s + b"\0")
    r.write(r.arg(0), struct.pack("<Q", p))
    return r.arg(0)


PRINTF = {"?printf@ndStringUtils@@YA?BV?$ndStringBase@D@@PEBDZZ": printf}


class Cache:
    """A CShaderCache whose loading strategies are fakes."""

    def __init__(self, w, count=None):
        self.w = w
        n = lambda: rng.choice((0, 1, 6, 20)) if count is None else count
        self.shared = index(w, 2, n())
        self.parts = [index(w, 1, n()) for _ in range(8)]
        self.va = w.alloc(0x290)
        self.strategies = [w.alloc(struct.pack("<Q6xH", w.va(f"??_7{STRATEGY}@@6B@"), rng.choice((0, 1, 1))))
                           for _ in range(2)]
        w.write(self.va + 0x28, struct.pack("<QQI", *self.strategies, rng.randrange(2)))
        w.write(self.va + 0x40, self.shared[0])
        for i, p in enumerate(self.parts):
            w.write(self.va + 0x70 + 0x20 * i, p[0])
        for i in range(10):
            if rng.random() < 0.8:
                w.write(self.va + 0x170 + 16 * i, struct.pack("<QQ", 0xAAA0 + i, w.va(E)))
        w.u64(self.va + 0x210, w.string(rng.choice(("engine\\shaders\\obj\\", "", None))))
        w.u8(self.va + 0x274, rng.randrange(2))

    def name(self):
        return some(self.shared[1] + [n for p in self.parts for n in p[1]])


def load_file(r):
    """A request that holds nothing yet, unless the strategy (its bytes 14 and 15) refuses."""
    r.m.calls.append(("load", r.arg(0), r.cstr(1)))
    return r.alloc(16) if r.read(r.arg(0) + 14, 1)[0] else 0


def destroy(r):
    r.m.calls.append(("destroy", r.arg(0), r.arg(1), r.arg(2) & 0xFF))
    return 0


def exists(seed):
    def setup(w):
        rng.seed(seed)
        c = Cache(w, 0 if seed == 0 else None)
        bits = rng.choice((0, 1, 2, 3, 1 << rng.randrange(10), 0x103, rng.getrandbits(10), 1 << 31, 1 << 10))
        return [c.va, w.alloc(struct.pack("<I", c.name())), bits, 0]
    return setup


def exists_all(seed):
    """The same names in every index, so that a shader can have all parts."""
    def setup(w):
        rng.seed(seed)
        c = Cache(w)
        for i in range(10):
            names = sorted({5, 9, *rng.sample(range(30), 5)})
            if i == 0:
                w.write(c.va + 0x40, w.vector([struct.pack("<3I", n, 1, 1) for n in names]))
            elif i > 1:
                w.write(c.va + 0x70 + 0x20 * (i - 2), w.vector([struct.pack("<2I", n, 1) for n in names]))
        return [c.va, w.alloc(struct.pack("<I", rng.choice((5, 9, rng.randrange(30))))), rng.choice((0x3FF, 0x303)), 0]
    return setup


def load_part(seed):
    def setup(w):
        rng.seed(seed)
        c = Cache(w)
        kind = rng.randrange(10)
        names = c.shared[1] if kind < 2 else c.parts[kind - 2][1]
        w.write(c.va, w.vector([rng.randbytes(32) for _ in range(rng.choice((0, 1, 4)))]))
        return [c.va, kind, name_arg(w, names), rng.getrandbits(64)]
    return setup


def callback(w):
    """A CSimpleCallback1: none, a plain function, or an invoker the callback owns."""
    kind = rng.randrange(3)
    if kind < 2:
        return struct.pack("<QQ", 0x1234 * kind, w.va(E) * kind)
    return struct.pack("<QQ", w.alloc(struct.pack("<QQ", table(w, A, B, D), 77)) | 1 << 63, w.va(E))


def duplicate(r):
    p = r.alloc(16)
    r.write(p, r.read(r.arg(0), 16))
    return p


def get_data(seed):
    def setup(w):
        rng.seed(seed)
        c = Cache(w)
        size = rng.choice((0, 1, 3))
        w.write(c.va + 0x10, w.vector([callback(w) + rng.randbytes(8) for _ in range(size)], size + rng.choice((0, 2))))
        flags = [rng.randrange(2) for _ in range(3)]
        return [c.va, w.alloc(struct.pack("<I", c.name())), rng.getrandbits(64), w.alloc(callback(w)), *flags]
    return setup


def tick(r):
    clock, step = r.m.vas[CLOCK][0], r.m.vas[STEP][0]
    now = struct.unpack("<I", r.read(clock, 4))[0]
    r.write(clock, struct.pack("<I", now + r.read(step, 1)[0]))
    parts, size = struct.unpack("<QI", r.read(r.m.u64(r.m.vas[TESTED][0]) + 0x278, 12))
    for i in range(size):  # padding the original leaves uninitialised, after a shader that lacks a part
        r.write(parts + 16 * i + 4, bytes(4))
    return now


def made(r):
    """Both kinds of callback: a part made from a blob (unless its data starts with a zero), or a shader's parts."""
    r.m.calls.append(("callback", r.arg(0)))
    if r.arg(0) >> 4 == 0xAAA:
        first = r.read(r.m.u64(r.arg(1)), 1)[0]
        r.m.calls.append(("part", first))
        if not first:
            return 0
        p = r.alloc(16)
        r.write(p, struct.pack("<QQ", 0, first))
        return p
    data, size = struct.unpack("<QI", r.read(r.arg(1), 12))
    for i in range(size):
        kind, _, part = struct.unpack("<IIQ", r.read(data + 16 * i, 16))
        r.m.calls.append(("has", kind, part))
        r.write(data + 16 * i + 4, bytes(4))  # padding the original leaves uninitialised
    return 0


def update(seed):
    def setup(w):
        rng.seed(seed)
        c = Cache(w, rng.choice((3, 20)))
        w.u8(w.va(f"?s_UpdatesPaused@{C}@@0_NA"), rng.random() < 0.05)
        w.u64(w.va(FREQUENCY), rng.choice((1000, 1049, 1000000)))
        w.u8(w.va(STEP), rng.choice((0, 1, 5, 7)))
        w.u32(w.va(CLOCK), 100)
        w.u64(w.va(TESTED), c.va)
        for i in range(10):
            w.write(c.va + 0x170 + 16 * i, struct.pack("<QQ", 0xAAA0 + i, w.va(E)))
        files, shaders = [], []
        for _ in range(rng.choice((0, 1, 2, 8))):
            kind = rng.randrange(10)
            names = c.shared[1] if kind < 2 else c.parts[kind - 2][1]
            ready = rng.random() < 0.7
            data = w.alloc(struct.pack("<QQ", w.alloc(bytes([rng.choice((0, 1, 2, 3))])) if ready else 0, 1))
            files.append(struct.pack("<IIQQQ", some(names), kind, data, rng.choice(c.strategies), 0))
        for i in range(rng.choice((0, 1, 2, 6))):
            name, bits = c.name(), 0
            have = [k for k in range(10) if c.has(k, name)]
            lack = [k for k in range(10) if k not in have]
            bits = sum(1 << k for k in have if rng.random() < 0.8)
            # A shader that isn't ready leaves the parts it has in the helper, padding and all. The last one looked at
            # (the first in the list) therefore lacks its first part or none.
            if lack and rng.random() < 0.4:
                k = rng.choice(lack)
                bits = bits | 1 << k if i else bits >> k << k | 1 << k
            shaders.append(callback(w)[:8] + struct.pack("<QII", w.va(E), name, bits))
        w.write(c.va, w.vector(files))
        w.write(c.va + 0x10, w.vector(shaders))
        size = rng.choice((0, 0, 2))
        w.write(c.va + 0x278, w.vector([bytes(16)] * size, rng.choice((size, 12))))
        return [c.va]
    return setup


def has(self, kind, name):
    raw, names, numbers = self.shared if kind < 2 else self.parts[kind - 2]
    bank = kind if kind < 2 else 0
    if name not in names:
        return False
    data, size = struct.unpack_from("<QI", raw, 16 * (1 + bank))
    for i in range(size):
        number, part = struct.unpack("<QQ", self.w.read(data + 16 * i, 16))
        if number == numbers[names.index(name)][bank]:
            return part != 0
    return False


Cache.has = has


def reload(seed):
    def setup(w):
        rng.seed(seed)
        c = Cache(w, 0)
        w.write(c.va + 0x220, struct.pack("<10Q", 3, *(rng.choice((3, 5)) for _ in range(9))))  # vertex shaders always
        fs = w.alloc(w.va(E).to_bytes(8, "little") * 2)
        w.u64(fs, table(w, *[E] * 10, D))
        w.u64(c.va + 0x20, fs if rng.random() < 0.6 else 0)
        w.u64(w.va(FREQUENCY), fs)
        swap = rng.randrange(2)
        w.u8(c.va + 0x274, swap)
        for s in c.strategies:
            e = ">" if swap else "<"
            body = struct.pack(e + "5I", 2, 7, 70, 3, 30)
            raw = struct.pack(e + "6I", 24 + len(body), 0x48454144, 0xD0000, 20 + len(body), len(body), 0) + body
            w.u64(s + 8, w.alloc(struct.pack("<QQ", w.alloc(raw), len(raw))) if rng.random() < 0.8 else 0)
        return [c.va, rng.randrange(2)]
    return setup


def load_index_file(r):
    r.m.calls.append(("load", r.arg(0), r.cstr(1)))
    if r.cstr(1).endswith(b"dso"):
        return 0
    return r.m.u64(r.arg(0) + 8)


def file_time(r):
    r.m.calls.append(("time", r.arg(0), r.cstr(1)))
    r.write(r.arg(2), struct.pack("<Q", 5))
    return 1


CASES = [
    {"name": "?GetHashedName@?A0x057db614@@YA?AV?$ndStringBase@D@@_KPEBD@Z", "ret": "ptr", "fakes": PRINTF,
     "inputs": [(lambda n, e: lambda w: [w.alloc(8), n, w.cstr(e)])(n, e) for n in (0, 0x7F, 0x80, 0x2CD, 0x1234567890)
                for e in ("", ".pso")]},
    {"name": f"?GetEntry@?$CIndex@$01@{C}@@AEAAPEAUSHashIndex@12@AEBVCStringID@@@Z", "ret": "ptr",
     "inputs": on_index(2, lambda w, names, numbers: [name_arg(w, names)])},
    {"name": f"?GetData@?$CIndex@$00@{C}@@AEAAPEAUSHashData@12@KK@Z", "ret": "ptr",
     "inputs": on_index(2, lambda w, names, numbers: [rng.randrange(0xFE, 0x12A), rng.randrange(2)])},
    {"name": f"?Clear@?$CIndex@$01@{C}@@QEAAXXZ", "ret": "void", "inputs": on_index(2, lambda *_: []),
     "fakes": {A: lambda r: 0}, "observe": {A: 2}},
    *({"name": f"?AddEntryInternal@?$CIndex@$0{n - 1}@{C}@@QEAAXAEBVCStringID@@KI@Z", "ret": "void",
       "inputs": on_index(n, lambda w, names, numbers, b=b: [name_arg(w, names), rng.getrandbits(32), b]),
       "fakes": sort2(b)} for n, b in ((1, 0), (2, 0))),
    {"name": f"?GetEntryData@?$CIndex@$00@{C}@@QEBAPEAVCCacheableData@2@AEBVCStringID@@I@Z", "ret": "ptr",
     "inputs": on_index(1, lambda w, names, numbers: [name_arg(w, names), 0])},
    *({"name": f"?SetEntryData@?$CIndex@$0{n - 1}@{C}@@QEAAXAEBVCStringID@@PEAVCCacheableData@2@I@Z", "ret": "void",
       "inputs": on_index(n, lambda w, names, numbers, n=n: [name_arg(w, names), w.alloc(8), rng.randrange(n)]),
       "fakes": SORTS} for n in (1, 2)),
    {"name": f"?Load@?$CIndex@$00@{C}@@QEAAXAEBVCDataBlob@@_NI@Z", "ret": "void", "inputs": load_index(1, 0), "fakes": SORTS},
    {"name": f"?Load@?$CIndex@$01@{C}@@QEAAXAEBVCDataBlob@@_NI@Z", "ret": "void", "inputs": load_index(2, 1), "fakes": sort2(1)},
    {"name": f"?Reload@{C}@@QEAAX_N@Z", "ret": "void", "inputs": [reload(i) for i in range(60)],
     "fakes": {**sort2(0), LOAD: load_index_file, DESTROY: destroy, D: file_time,
               "?GetInstance@IFileSystem@@SAPEAV1@XZ": lambda r: r.m.u64(r.m.vas[FREQUENCY][0])}},
    {"name": f"?Exists@{C}@@QEAA_NAEBVCStringID@@K_K@Z", "ret": "bool",
     "inputs": [exists(i) for i in range(200)] + [exists_all(i) for i in range(100)]},
    {"name": f"?LoadPart@{C}@@AEAA_NW4Type@ShaderPart@@AEBVCStringID@@_K@Z", "ret": "bool",
     "inputs": [load_part(i) for i in range(200)], "fakes": {**PRINTF, LOAD: load_file}},
    {"name": f"?GetData@{C}@@QEAA_NAEBVCStringID@@_KAEBV?$CSimpleCallback1@XAEA" + VEC % f"SShaderPartData@{C}"
     + "@@_N33@Z", "ret": "bool", "inputs": [get_data(i) for i in range(300)],
     "fakes": {**PRINTF, LOAD: load_file, A: lambda r: 0, D: duplicate}, "observe": {A: 2, D: 1}},
    {"name": f"?Update@{C}@@QEAAXXZ", "ret": "void", "inputs": [update(i) for i in range(500)],
     "fakes": {**SORTS, TIME: tick, E: made, READY: lambda r: r.m.u64(r.arg(1)) != 0, DESTROY: destroy, A: lambda r: 0,
               D: duplicate}, "observe": {READY: 2, A: 2, D: 1}},
]
