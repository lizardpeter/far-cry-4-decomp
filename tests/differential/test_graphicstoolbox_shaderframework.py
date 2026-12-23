"""code/graphicstoolbox/shaderframework: shaderhandlermanager.cpp and its PC part, renderlist.cpp, renderlistsort.cpp"""
import random
import struct
import zlib

rng = random.Random(3)
B, M = "CShaderHandlerManagerBase", "CShaderHandlerManager"
JOB = "PEBVCRenderJob@@"
NAMES = ["SHADOW", "DEPTH", "SKINNING", "ALPHA_TEST", "SUN", "LAYERS", "", "Shadow", "BLENDFACTOR", "X"]
SET = "?SetContent@CStringID@@AEAAXPEBD_N1@Z"
A, D = "?Execute@CShaderReInitStreamerCommand@@EEAAXXZ", "?Execute@CShaderStopStreamerCommand@@EEAAXXZ"  # stand-ins
PUSH = "?Push@?$LockFreeStack@_KV?$LockFreeNodeDispenser@_K@Gear@@@Gear@@QEAAXAEB_K@Z"
CACHED = f"?GetShaderHandlerFromCache@{M}@@EEAA_N_KAEAVCShaderInfo@{B}@@@Z"
TIME = "?GetTimeValue@CHighPerfTimer@@SA_KXZ"
CLOCK = "?m_numActiveRequests@CShaderLoadingStrategyAsynchronous@@0IA"


def crc(name):
    return zlib.crc32(name.encode())


def set_content(r):
    r.write(r.arg(0), struct.pack("<I", zlib.crc32(r.cstr(1))))
    return 0


def options(w, head, names):
    """An ndMap<CStringID, CShaderOption> at `head`: a search tree over the names' CRCs."""
    items = sorted((crc(n), n, rng.randrange(9, 64), rng.choice((-1, 0, 1, 2, 3, 4, 7, 8, 255, 0x7FFFFFFE))) for n in names)

    def build(lo, hi, parent):
        if lo >= hi:
            return 0
        mid = (lo + hi) // 2
        key, name, shift, most = items[mid]
        node = w.alloc(0x38)
        w.write(node + 0x20, struct.pack("<IIQIi", key, 0, w.string(name), shift, most))
        w.write(node, struct.pack("<QQQI", build(lo, mid, node), build(mid + 1, hi, node), parent, 1))
        return node
    root = build(0, len(items), head)
    w.write(head, struct.pack("<QQQQI", head, head, root, 0, len(items)))


class Manager:
    def __init__(self, w, families=3):
        self.w, self.va = w, w.alloc(0x200)
        self.families = []
        for i in range(families):
            f = w.alloc(0x360)
            w.u64(f, w.string(rng.choice((f"Family{i}", "", None))))
            for bit in range(64):
                w.u64(f + 0x18 + 8 * bit, rng.choice((0, rng.getrandbits(64))))
            options(w, f + 0x218, rng.sample(NAMES, rng.randrange(len(NAMES))))
            w.u64(f + 0x258, rng.choice(((1 << 64) - 1, 0xFFFFFFFFFFFFF9FF)))
            w.write(f + 0x260, w.vector([struct.pack("<Q", w.string(rng.choice((n, None)))) for n in
                                        rng.sample(NAMES, rng.randrange(5))]))
            w.u64(f + 0x290, rng.choice((0, 0, 1)))
            w.write(f + 0x298, rng.randbytes(0x30))
            self.families.append(f)
        w.write(self.va + 0x40, w.vector([struct.pack("<Q", f) for f in self.families]))
        w.write(self.va + 0x60, w.vector([struct.pack("<QQ", w.string(rng.choice((n, None))), 1)
                                          for n in rng.sample(NAMES, 6)]))
        w.u32(self.va + 0x80, rng.randrange(4))
        w.u64(self.va, w.va(f"??_7{M}@@6B@"))
        ids = {self.id() & 0xFFFFFFFFFFFFF9FF for _ in range(rng.choice((0, 1, 12)))} | \
              {self.id() for _ in range(rng.choice((0, 1, 6)))}
        self.ids = sorted(ids - {0})
        w.write(self.va + 0x30, w.vector([struct.pack("<QQ", i, self.info()) for i in self.ids]))
        w.u32(self.va + 0x15C, 5)

    def id(self):
        return rng.choice((0, rng.getrandbits(55) << 9, rng.getrandbits(2) << 9)) | rng.randrange(1, len(self.families) + 1)

    def some(self):
        return rng.choice([*self.ids * 2, *(i | 0x600 for i in self.ids), 0, self.id()])

    def info(self):
        if rng.random() < 0.3:
            return 0
        return self.w.alloc(struct.pack("<QB7xB7x", rng.choice((0, 0x5000)),
                                        rng.choice((0, 0, 1, 2, 4, 8, 16, 32, 0x3F, 0x0A)), rng.choice((0, 0, 0, 2))))


def on(fn, n=120):
    """`fn(world, manager)` gives the arguments after `this`."""
    def make(seed):
        def setup(w):
            rng.seed(seed)
            m = Manager(w)
            return [m.va, *fn(w, m)]
        return setup
    return [make(i) for i in range(n)]


def name(w):
    return w.cstr(rng.choice(NAMES))


def flag():
    return rng.randrange(2)


def token(seed):
    def setup(w):
        rng.seed(seed)
        n = rng.choice((0, 1, 4))
        items = [struct.pack("<Q", w.string("A")) for _ in range(n)]
        return [w.alloc(struct.pack("<Q", 0) + w.vector(items, n + flag())), w.alloc(struct.pack("<Q", w.string(NAMES[seed % 9])))]
    return setup


def defines(w, m):
    text = rng.choice((" ", ",", "\t\r\n")).join(rng.choice(NAMES) for _ in range(rng.randrange(6)))
    return [w.cstr(text), m.some(), flag(), flag()]


def part(seed):
    def setup(w):
        rng.seed(seed)
        manager, request = w.alloc(0x200), w.alloc(0xA0)
        w.f32(manager + 0x100, rng.choice((0.0, 0.5, 1.0, 1.0000001, 14.0, 15.0, 15.5)))
        w.u32(request + 0x9C, rng.choice((0, 1, -1, 3)))
        w.u64(w.va("?ms_instance@CRequestManager@@1PEAV1@EA"), request)
        w.write(w.va("?s_kfPeriod@CHighPerfTimer@@2NB"), struct.pack("<d", rng.choice((1e-4, 1 / 3515.625))))
        w.u32(w.va(CLOCK), rng.randrange(1000, 90000))
        return [manager, w.alloc(struct.pack("<QI4x", w.alloc(bytes(8)), rng.randrange(1, 9999)))]
    return setup


def tick(r):
    clock = r.m.vas[CLOCK][0]
    now = struct.unpack("<I", r.read(clock, 4))[0]
    r.write(clock, struct.pack("<I", now * 7 % 100003))
    return now + (1 << 40)


def created(r):
    r.m.calls.append(("constructor", r.arg(0)))
    return r.arg(0)


PARTS = {kind: {f"??0C{data}ShaderData@@QEAA@XZ": created,
                f"?Initialize@C{data}ShaderData@@QEAAXPEBKI@Z": lambda r: r.m.calls.append(
                    ("initialize", r.arg(0), r.arg(1), r.arg(2) & 0xFFFFFFFF)) or 0, TIME: tick}
         for kind, data in ((k, k) for k in ("Vertex", "Pixel", "Compute", "Geometry", "Hull", "Domain"))}


def from_cache(r):
    """Loading: some shaders are there at once, some later, some not at all."""
    r.m.calls.append(("cache", r.arg(0), r.arg(1), r.arg(2)))
    kind = (r.arg(1) >> 9) % 3
    if kind == 1:
        r.write(r.arg(2), struct.pack("<Q", 0x7000))
    return kind != 2


def push(r):
    r.m.calls.append(("queue", r.arg(0), r.m.u64(r.arg(1))))
    return 0


NODES = "@?$LockFreeNodeStack@PEAVCBatchUpdateTask@@@Gear@@QEAA%sPEAV?$LockFreeNode@PEAVCBatchUpdateTask@@@2@%s"


def pop_node(r):
    r.m.calls.append(("node", r.arg(0)))
    return r.alloc(16)


def push_node(r):
    r.m.calls.append(("queue", r.arg(0), r.m.u64(r.arg(1) + 8)))
    return 0


# The original has GetShaderHandler and the push inlined into RetrieveShaderHandlers: only the list of nodes is faked.
QUEUE = {"?Pop" + NODES % ("", "XZ"): pop_node, "?Push" + NODES % ("X", "@Z"): push_node}


def job(w):
    return w.alloc(struct.pack("<QQQ20xif4xQ", rng.choice((0, 1, 2, 1 << 63)), 0, rng.choice((0x10, 0x20, 1 << 40)),
                               rng.choice((-777, -777, -1, 0, 1)), rng.choice((rng.uniform(-3, 3), 1.0, 1.5, 2.0, 0.0, 1e10,
                                                                               -1.0, -0.5, 1.25, 3e9)),
                               rng.choice((0x10, 0x20, 1 << 41))))


def two_jobs(seed):
    def setup(w):
        rng.seed(seed)
        return [job(w), job(w)]
    return setup


PREDICATES = [f"??$PredRenderJobSort{n}@VCRenderJob@@@RenderListSort@@YA_N{JOB}0@Z" for n in
              ("Shader", "LayerShader", "FrontToBackShader", "FrontToBack", "BackToFront", "BackToFrontShader")]
SORT, STABLE = ("??$_Sort@PEAPEAK_JV?$pointer_to_binary_function@PEBKPEBK_NP6A_NPEBK0@Z@std@@@std@@YAXPEAPEAK0_J"
                "V?$pointer_to_binary_function@PEBKPEBK_NP6A_NPEBK0@Z@0@@Z",
                "??$stable_sort@PEAPEAKV?$pointer_to_binary_function@PEBKPEBK_NP6A_NPEBK0@Z@std@@@std@@YAXPEAPEAK0"
                "V?$pointer_to_binary_function@PEBKPEBK_NP6A_NPEBK0@Z@0@@Z")


def sort(method):
    def setup(w):
        rng.seed(method)
        return [method, 0x5000, 0x5000 + 8 * method]
    return setup


def render_list(w, jobs, handlers=0, managed=True):
    m = Manager(w)
    if managed:
        w.u64(w.va(f"?ms_instance@{M}@@1PEAV1@EA"), m.va)
    items = [job(w) for _ in range(jobs)]
    for i in items:
        w.u64(i, m.some() or m.id())
    return w.alloc(w.vector([struct.pack("<Q", i) for i in items], jobs + rng.choice((0, 3))) + struct.pack("<Q", 0)
                   + w.vector([bytes(8)] * handlers, handlers + flag()) + struct.pack("<I4B", 9, 1, 1, 1, 0))


def listed(fn, n=60):
    def make(seed):
        def setup(w):
            rng.seed(seed)
            r = render_list(w, rng.choice((0, 1, 5, 16, 20)), rng.choice((0, 7, 32)))
            return [r, *fn(w, r)]
        return setup
    return [make(i) for i in range(n)]


def released(w, r):
    w.u64(r + 0x10, rng.choice((0, w.alloc(8))))
    w.u64(w.va("?ms_instance@CRenderListJobManager@@1PEAV1@EA"), 0x6000)
    return []


HANDLERS = {PUSH: push, CACHED: from_cache, SET: set_content}
STRING = {SET: set_content}
CASES = [
    {"name": "??0CShaderCompileOptions@@QEAA@XZ", "ret": "ptr", "inputs": [lambda w: [w.alloc(b"\xFF" * 80)]]},
    {"name": "?OnToken@CDefinesTokenizer@?A0x057db614@@EEAAXAEBV?$ndStringBase@D@@@Z", "ret": "void",
     "inputs": [token(i) for i in range(30)]},
    {"name": f"?ResetShaderFamilyOptions@{B}@@QEAAXXZ", "ret": "void", "inputs": on(lambda w, m: [], 5)},
    {"name": f"?GetShaderFamily@{B}@@QEBAAEBVCShaderFamily@@_K@Z", "ret": "ptr", "inputs": on(lambda w, m: [m.id()], 20)},
    {"name": f"?GetShaderFamilyName@{B}@@QEBAPEBD_K@Z", "ret": "ptr", "inputs": on(lambda w, m: [m.some() + flag()], 60)},
    {"name": f"?GetShaderOption@{B}@@IEBAPEBVCShaderOption@@_KPEBD_N@Z", "ret": "ptr", "fakes": STRING,
     "inputs": on(lambda w, m: [m.some(), name(w), flag()])},
    {"name": f"?GetShaderOptionBitMask@{B}@@QEBA_K_KPEBD_N@Z", "ret": "u64", "fakes": STRING,
     "inputs": on(lambda w, m: [m.some(), name(w), flag()])},
    {"name": f"?GetShaderOptionBitShift@{B}@@QEBAK_KPEBD_N@Z", "ret": "u32", "fakes": STRING,
     "inputs": on(lambda w, m: [m.some(), name(w), flag()])},
    {"name": f"?GetShaderOptionMaxValue@{B}@@QEBAK_KPEBD_N@Z", "ret": "u32", "fakes": STRING,
     "inputs": on(lambda w, m: [m.some(), name(w), flag()])},
    {"name": f"?MakeCommonShaderID@{B}@@QEBA_K_KK@Z", "ret": "u64",
     "inputs": on(lambda w, m: [m.id(), rng.choice((0xFFFFFFFF, rng.randrange(64)))])},
    {"name": f"?GetCommonOptionBitMask@{B}@@QEBA_KPEBD@Z", "ret": "u64", "inputs": on(lambda w, m: [name(w)])},
    {"name": f"?GetCommonOptionBitShift@{B}@@QEBAKPEBD@Z", "ret": "u32", "inputs": on(lambda w, m: [name(w)])},
    {"name": f"?FilterCommonOptions@{B}@@QEBA_K_K@Z", "ret": "u64", "inputs": on(lambda w, m: [m.some()], 40)},
    {"name": f"?HasDefine@{B}@@QEBA_N_KPEBD@Z", "ret": "bool", "inputs": on(lambda w, m: [m.id(), name(w)], 200)},
    {"name": f"?GetBitMask@{B}@@QEAA_KPEBD_K_N2@Z", "ret": "u64", "inputs": on(defines, 300), "fakes": STRING},
    {"name": f"?IsLoadingShadersFromArchive@{B}@@QEBA_NXZ", "ret": "bool", "inputs": on(lambda w, m: [], 20)},
    {"name": f"?GetCsmExclusionMask@{B}@@QEBAK_K@Z", "ret": "u32", "inputs": on(lambda w, m: [m.id()], 20)},
    {"name": f"?EnableAsynchShaderLoading@{M}@@QEAAX_N@Z", "ret": "void",
     "inputs": [(lambda v: lambda w: [w.alloc(struct.pack("<16xQ", w.alloc(b"\xFF" * 0x40))), v])(v) for v in (0, 1)]},
    *({"name": f"?On{k}ShaderPartLoaded@{M}@@AEAAPEAVCCacheableData@CShaderCache@@AEBVCDataBlob@@@Z", "ret": "ptr",
       "inputs": [part(i) for i in range(60)], "fakes": f} for k, f in PARTS.items()),
    {"name": f"?PrefetchShaderHandler@{M}@@QEAAX_K@Z", "ret": "void", "inputs": on(lambda w, m: [m.some()]), "fakes": HANDLERS},
    {"name": f"?LoadShaderHandler@{M}@@IEAAX_K@Z", "ret": "void", "inputs": on(lambda w, m: [m.some()], 300), "fakes": HANDLERS},
    {"name": f"?GetShaderHandler@{M}@@QEAAPEAVCShaderHandler@@_K_N111@Z", "ret": "ptr", "fakes": HANDLERS,
     "inputs": on(lambda w, m: [m.some(), flag(), flag(), flag(), flag()], 600)},
    {"name": f"?ReloadShaderFamily@{M}@@EEAAXI@Z", "ret": "void", "inputs": on(lambda w, m: [rng.randrange(4)], 60)},
    *({"name": n, "ret": "bool", "inputs": [two_jobs(i) for i in range(600)]} for n in PREDICATES),
    {"name": "?Sort@RenderListSort@@YAXW4ESortMethod@1@PEAPEAVCRenderJob@@1@Z", "ret": "void",
     "inputs": [sort(i) for i in range(12)], "fakes": {SORT: lambda r: 0, STABLE: lambda r: 0},
     "observe": {SORT: 4, STABLE: 3}},
    {"name": "??0CRenderList@@QEAA@_NW4ESortMethod@RenderListSort@@PEBD@Z", "ret": "ptr",
     "inputs": [lambda w: [w.alloc(b"\xFF" * 0x30), 1, 2, 0]]},
    {"name": "??1CRenderList@@QEAA@XZ", "ret": "void", "inputs": listed(released, 30),
     "fakes": {"?ReleaseRenderListJob@CRenderListJobManager@@QEAAXPEAVCRenderListJob@@@Z": lambda r: 0},
     "observe": {"?ReleaseRenderListJob@CRenderListJobManager@@QEAAXPEAVCRenderListJob@@@Z": 2}},
    {"name": "?Clear@CRenderList@@QEAAXXZ", "ret": "void", "inputs": listed(lambda w, r: [], 30)},
    {"name": "?AddRenderJob@CRenderList@@QEAAXAEAVCRenderJob@@HMQEAPEBVIShaderParameterProvider@@I@Z", "ret": "void",
     "inputs": listed(lambda w, r: [job(w), rng.randrange(-9, 9), ("f", rng.uniform(-9, 9)), 0, 0])},
    {"name": "?RetrieveShaderHandlers@CRenderList@@AEAAX_K@Z", "ret": "void", "fakes": {CACHED: from_cache, **QUEUE},
     "inputs": listed(lambda w, r: [rng.choice((0, 0x600))], 100)},
    {"name": "?SortAndRetrieve@CRenderList@@QEAAXW4ESortMethod@RenderListSort@@_K@Z", "ret": "void",
     "inputs": listed(lambda w, r: [rng.randrange(9), rng.choice((0, 0x600))]),
     "fakes": {"?Sort@RenderListSort@@YAXW4ESortMethod@1@PEAPEAVCRenderJob@@1@Z": lambda r: 0, CACHED: from_cache, **QUEUE},
     "observe": {"?Sort@RenderListSort@@YAXW4ESortMethod@1@PEAPEAVCRenderJob@@1@Z": 3}},
    {"name": "?AsyncDraw@CRenderList@@QEAAXXZ", "ret": "void", "inputs": listed(lambda w, r: [], 3)},
]
