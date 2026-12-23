"""code/core/mem: the bucket allocator, CMemMng, frame heaps, and the low-level wrappers. dlmalloc is a model; Windows'
page functions are too, with their calls compared."""
import random
import struct

from harness import ALLOCATORS, TLS

REAL = tuple(ALLOCATORS)
BUCKETS = [8, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0x100]
PAGE = 0x10000
THREAD_HEAP = TLS + 0x1000 + 0x10

A = "?{}@MemMngBucketAllocator@@"
ALLOC, FREE = A.format("Alloc") + "SAPEAX_K0@Z", A.format("Free") + "SAXPEAX@Z"
ALLOC_PAGE, ADD_PAGE = A.format("AllocPage") + "CAPEAE_K@Z", A.format("AddPage") + "CAXPEAEE@Z"
FREE_PAGE = A.format("FreePage") + "CAXPEAE@Z"
NMALLOC, NFREE = "?NMalloc@CMemMng@@SAPEAXKK@Z", "?NFree@CMemMng@@SAXPEAX@Z"
START, END = "?m_startMem@MemMngBucketAllocator@@0PEAXEA", "?m_endMem@MemMngBucketAllocator@@0PEAXEA"
FREE_PAGES = "?s_freePagesStorage@MemMngBucketAllocator@@0PAEA"
STORAGE, PAGES = "?s_bucketStorage@MemBucket@@0PAEA", "?s_bucketPageStorage@MemBucketPage@@0PAEA"
LOW = "@MemMngLowLevelAlloc@@"
MEMALIGN = "?internal_memalign" + LOW + "YAPEAXPEAUmalloc_state@1@_K1@Z"
LOCK = "?m_critFrame@CMemFrameHeap@@0VCCritSection@@A"


def log(name, count, fn):
    def model(r):
        r.m.calls.append((name, *(r.m.canon(r.arg(i)) & (0xFFFFFFFF if i else ~0) for i in range(count))))
        return fn(r)
    return model


def dlmalloc(r):
    size = r.arg(0)
    if size > 0x100000:
        return 0
    p = r.alloc(size + 16) + 16
    r.m.sizes[p] = size
    r.write(p - 8, struct.pack("<Q", (size + 23 & ~15) | 3))
    return p


def memalign(r):
    align, size = r.arg(1), r.arg(2)
    p = r.alloc(size + 2 * align) + align & -align
    r.m.sizes[p] = size
    return p


FAKES = {"dlmalloc": log("dlmalloc", 1, dlmalloc), "dlfree": log("dlfree", 1, lambda r: r.m.free(r.arg(0))),
         MEMALIGN: log("memalign", 3, memalign)}
IMPORTS = {"VirtualAlloc": log("VirtualAlloc", 4, lambda r: r.arg(0) or 0x20000000),
           "VirtualFree": log("VirtualFree", 3, lambda r: 1),
           "EnterCriticalSection": log("Enter", 1, lambda r: 0), "LeaveCriticalSection": log("Leave", 1, lambda r: 0),
           "InitializeCriticalSection": log("Init", 1, lambda r: 0),
           "DeleteCriticalSection": log("Delete", 1, lambda r: 0)}


def lock(w, va):
    w.u64(va, va + 8)


def boot(w, pages=3, full=False):
    """The state MemMngBucketAllocator::Init leaves, over a range with `pages` pages behind it."""
    base = w.alloc(PAGE * (pages + 1)) + PAGE - 1 & -PAGE
    w.u64(w.va(START), base)
    w.u64(w.va(END), base + 0x10000000)
    free = [base + PAGE * i for i in range(pages)]
    data = w.alloc(struct.pack(f"<{pages}Q", *free))
    w.write(w.va(FREE_PAGES), struct.pack("<QII", data, 0 if full else pages, pages << 6))
    lock(w, w.va("?s_freePagesLockStorage@MemMngBucketAllocator@@0PAEA"))
    w.write(w.va("ms_PageMapping"), b"\xFF" * 0x1000)
    table, b = [], 0
    for size in range(4, 0x101, 4):
        table.append(b)
        b += size == BUCKETS[b]
    w.write(w.va("?BucketSizeListLookUp@MemMngBucketAllocator@@0PAEA"), bytes(table))
    for i in range(16):
        at = w.here(STORAGE) + 0x100 * i
        w.u64(at + 0x48, at)
        w.u64(at + 0x88, at)
    w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), 1)
    low = w.alloc(bytes(0x30))
    lock(w, low)
    w.u64(w.va("?dlCS" + LOW + "3PEAVCCritSection@@EA"), low)
    lock(w, w.va(LOCK))
    frame = w.alloc(bytes(0x30))
    lock(w, frame)
    w.u64(w.va("?pcsMemMngFrame@CMemMng@@2PEAVCCritSection@@EA"), frame)
    w.u8(w.va("?s_initialized@MemMngBucketAllocator@@0_NA"), 1)
    w.write(TLS + 0x1008, struct.pack("<Q", 0x5EED))  # the queue's random counters
    return base


def run(w, name, *args, ret="ptr"):
    """A function of the image under test, to get to a state."""
    return w.m.call(w.here(name), list(args), ret)


def after(ops, last, **options):
    """Input: `ops` random allocations and frees by the image under test, then the call."""
    def setup(w):
        boot(w, **options)
        rng = random.Random(ops)
        live = []
        for _ in range(ops):
            if live and rng.random() < 0.4:
                run(w, NFREE, live.pop(rng.randrange(len(live))), ret="void")
            else:
                live.append(run(w, NMALLOC, rng.choice([1, 8, 9, 16, 100, 250, 256, 257, 300]), 0))
        w.m.calls.clear()
        return last(w, live)
    return setup


def page_of(w, size, take=0, page=0):
    """A page added to a bucket with `take` blocks taken; returns its memory."""
    mem = run(w, ALLOC_PAGE, BUCKETS.index(size))
    at = w.here(PAGES) + 0x30 * ((mem - w.m.u64(w.va(START))) // PAGE)
    for _ in range(take):
        run(w, "?Pop@CLockFreeListBase@@QEAAPEAXPEAK@Z", at + 0x10, 0)
    w.m.calls.clear()
    return mem, at


def push(w, size, node):
    run(w, "?PushBack@IPLFQueue@@QEAAXPEAVIPLFNode@@@Z", w.here(STORAGE) + 0x100 * BUCKETS.index(size), node, ret="void")


def bucket_alloc(size, state, **options):
    def setup(w):
        boot(w, **options)
        bucket = next(b for b in BUCKETS if b >= size)
        count = PAGE // bucket
        for take in {"empty": (), "partial": (3,), "last": (count - 1,), "whole": (0,), "two whole": (0, 0),
                     "whole, partial": (0, 5)}[state]:
            push(w, bucket, page_of(w, bucket, take)[1])
        w.m.calls.clear()
        return [size, 1]
    return setup


def bucket_free(size, taken, whole=False):
    def setup(w):
        boot(w)
        mem, at = page_of(w, size, taken)
        return [mem]
    return setup


def outside(w):
    base = boot(w)
    return [base - 0x40]


def free_page(cached, full_vector=False):
    def setup(w):
        pages = 40 if full_vector else 3  # so that the larger vector doesn't come from the buckets
        boot(w, pages=pages)
        mem, _ = page_of(w, 0x20)
        if cached:
            other, _ = page_of(w, 0x20)
            w.u64(w.here(STORAGE) + 0x100 * 2 + 0xC0, other)
        if full_vector:
            w.u32(w.va(FREE_PAGES) + 8, pages)
        return [mem]
    return setup


def alloc_page(bucket, **options):
    def setup(w):
        base = boot(w, **{k: v for k, v in options.items() if k != "cached"})
        if options.get("cached"):
            w.u64(w.here(STORAGE) + 0x100 * bucket + 0xC0, base)
        return [bucket]
    return setup


def add_page(bucket):
    def setup(w):
        return [boot(w) + PAGE, bucket]
    return setup


# --- frame heaps
def frame_heap(w, size=0x4000, used=0, full=0, active=1, peak=None, buffer=True, thread=True):
    ram = w.alloc(b"\x55" * (size + 0x10)) if buffer else 0
    w.m.sizes[ram] = size + 0x10
    cur = ram + used
    if buffer:
        w.u64(cur + 0x10, 0)
    heap = w.alloc(struct.pack("<QIIQQQ", w.m.u64(w.va("?m_heap@CMemFrameHeap@@0PEAV1@EA")),
                               size << 2 | active << 1 | full, 0, ram + peak if peak is not None else 0, ram, cur))
    w.u64(w.va("?m_heap@CMemFrameHeap@@0PEAV1@EA"), heap)
    if thread:
        w.write(THREAD_HEAP, struct.pack("<Q", heap))
    return heap


def blocks(w, heap, sizes, free=()):
    """Frame blocks in a heap, the ones in `free` already marked."""
    out = []
    ram, at = struct.unpack("<QQ", w.read(heap + 0x18, 16))
    prev = 0
    for i, n in enumerate(sizes):
        w.write(at, struct.pack("<IIQQ", n, i in free, at + 0x20 + n, prev))
        w.write(at + 0x20, bytes((i * 7 + k) & 0xFF for k in range(n)))
        out.append(at + 0x20)
        prev, at = at, at + 0x20 + n
    w.u64(at + 0x10, prev)
    w.u64(heap + 0x20, at)
    w.u64(heap + 0x10, at)
    return out


def with_heap(args, **options):
    def setup(w):
        boot(w)
        heap = frame_heap(w, **options)
        return args(w, heap)
    return setup


def in_frame(pick, sizes=(0x10, 0x40, 0x100), free=(), method=False, thread=True):
    """pick(block addresses, heap) -> the address passed."""
    def setup(w):
        boot(w)
        other = frame_heap(w, thread=False)
        theirs = blocks(w, other, (0x30, 0x20))
        heap = frame_heap(w, thread=thread)
        mine = blocks(w, heap, sizes, free)
        main = run(w, NMALLOC, 0x40, 0), run(w, NMALLOC, 0x400, 0)
        w.m.calls.clear()
        p = pick({"mine": mine, "theirs": theirs, "main": main, "ram": w.m.u64(heap + 0x18)})
        return [heap, p] if method else [p]
    return setup


PICKS = [lambda b: b["mine"][0], lambda b: b["mine"][1], lambda b: b["mine"][2], lambda b: b["theirs"][1],
         lambda b: b["main"][0], lambda b: b["main"][1], lambda b: b["ram"] + 0x3FFF, lambda b: b["ram"] + 0x20]
EDGES = PICKS[:-2] + [lambda b: b["ram"], lambda b: b["ram"] - 1, lambda b: b["ram"] + 0x3FFF,
                      lambda b: b["ram"] + 0x4000, lambda b: 0]
FRAME_FREES = [(p, f) for p in PICKS[:6] + PICKS[7:] for f in ((), (0,), (0, 1), (1,), (2,))]

SIZES = [1, 7, 8, 9, 15, 16, 17, 0x20, 0x21, 0xE0, 0xE1, 0xF0, 0xF1, 0x100, 0x101, 0x1000, 0]
ALIGNS = [0, 1, 4, 8, 16, 17, 32, 64, 128, 256, 512]


def in_heaps(size):
    """A heap address for NFree and its like: a bucket block or one of dlmalloc's."""
    def pick(w, live):
        return [run(w, NMALLOC, size, 0)]
    return pick


def flagged(flags):
    def setup(w):
        boot(w)
        return [w.alloc(struct.pack("<QQ", 0, 0x1230 | flags) + bytes(32)) + 16]
    return setup


def initialized(w):
    w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), 1)
    low = w.alloc(bytes(0x30))
    lock(w, low)
    w.u64(w.va("?dlCS" + LOW + "3PEAVCCritSection@@EA"), low)
    return []


def callbacks(entries, *args):
    def setup(w):
        w.write(w.va("aOutOfMemCB"), struct.pack("<4Q", *entries))
        return list(args)
    return setup


def new_frame(inited, heap):
    def setup(w):
        boot(w)
        w.u8(w.va("?m_inited@CMemFrameHeap@@2_NA"), inited)
        if heap:
            frame_heap(w, peak=0x3000, full=1)
        return [0x8000]
    return setup


def heaps(count):
    def setup(w):
        boot(w)
        w.u8(w.va("?m_inited@CMemFrameHeap@@2_NA"), 1)
        for i in range(count):
            ram = run(w, NMALLOC, [0x40, 0x4000, 0][i % 3] or 1, 0) if i % 3 < 2 else 0
            heap = run(w, NMALLOC, [0x30, 0x200][i % 2], 0)
            w.write(heap, struct.pack("<QIIQQQ", w.m.u64(w.va("?m_heap@CMemFrameHeap@@0PEAV1@EA")), 0x4002, 0, 0, ram, ram))
            w.u64(w.va("?m_heap@CMemFrameHeap@@0PEAV1@EA"), heap)
        w.m.calls.clear()
        return []
    return setup


# --- free-all pools
QUEUE = "CLockFreeQueueWord@@QEAA"


def pool(w, size=0x200, banks=2, maximum=4, counted=None):
    va = w.alloc(bytes(0x50))
    run(w, "??0" + QUEUE + "@K@Z", va, maximum + 16)
    for _ in range(banks):
        run(w, "?PushBack@" + QUEUE + "X_J@Z", va, run(w, NMALLOC, size, 0), ret="void")
    n = banks if counted is None else counted
    w.u32(va + 0x20, n)
    w.u32(va + 0x30, n)
    w.write(va + 0x40, struct.pack("<II", size, maximum))
    return va


def with_pool(last=lambda w, p: [p], **options):
    def setup(w):
        boot(w)
        args = last(w, pool(w, **options))
        w.m.calls.clear()
        return args
    return setup


def allocator(used, capacity=8):
    """An allocator that has taken `used` banks."""
    def last(w, p):
        banks = [struct.pack("<Q", run(w, NMALLOC, 0x200, 0)) for _ in range(used)]
        return [w.alloc(struct.pack("<QIIQ", p, 16, 0x200, 0) + w.vector(banks, capacity) + struct.pack("<QQ", 0x1111, 0x2222))]
    return last


def main_then(thread, args):
    def setup(w):
        boot(w)
        if thread:
            frame_heap(w)
        return args
    return setup


def case(name, ret, inputs, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "real": REAL, "fakes": FAKES, "imports": IMPORTS, **more}


M, F = "@CMemMng@@", "@CMemFrameHeap@@"
STATES = ["empty", "partial", "last", "whole", "two whole", "whole, partial"]
NEW_FRAMES = [dict(peak=p, full=f, used=0x40) for p in (None, 0, 0x100, 0x1FFF, 0x2000, 0x2001, 0x3000) for f in (0, 1)]
NEW_FRAMES += [dict(size=s, peak=p, full=f) for s in (0x8000, 0x8010) for p in (0x3FF0, 0x4000, 0x4010, 0x5FF0, 0x6000, 0x6010)
               for f in (0, 1)] + [dict(buffer=False)]
CASES = [
    case(A.format("Init") + "SAXXZ", "void", [initialized]),
    case(ALLOC, "ptr", [bucket_alloc(n, s) for n in (1, 8, 9, 16, 33, 0xE1, 0x100) for s in STATES]
         + [bucket_alloc(16, "empty", full=True), bucket_alloc(16, "empty", pages=1)]),
    case(ALLOC_PAGE, "ptr", [alloc_page(b) for b in range(16)] + [alloc_page(3, cached=True), alloc_page(3, full=True)]),
    case(ADD_PAGE, "void", [add_page(b) for b in range(16)]),
    case(FREE_PAGE, "void", [free_page(False), free_page(True), free_page(True, True)]),
    case(FREE, "void", [bucket_free(n, t) for n in (8, 0x30, 0x100) for t in (1, 2, PAGE // n)]),
    case("?gearMalloc@@YAPEAX_K0@Z", "ptr", [after(5, lambda w, live, n=n: [n | 7 << 32, 8]) for n in (24, 0x200)]),
    case("?gearRealloc@@YAPEAXPEAX_K1@Z", "ptr", [after(9, lambda w, live, n=n: [live[0], n | 7 << 32, 8]) for n in (24, 0x200)]),
    case("?gearFree@@YAXPEAX@Z", "void", [after(9, in_heaps(n)) for n in (24, 0x200)]),
    case("??0MemCounts" + M + "QEAA@XZ", "ptr", [[bytes(b"\xCC" * 0x510)]]),
    case("?NMalloc" + M + "SAPEAXKK@Z", "ptr", [after(0, lambda w, live, a=(n, a): list(a)) for n in SIZES for a in ALIGNS]
         + [after(k, lambda w, live, a=(n, 0): list(a)) for k in (10, 60) for n in (8, 100, 300)]
         + [after(0, lambda w, live, a=(n, 0): list(a), full=True) for n in (8, 256)]
         + [after(0, lambda w, live, a=(n, 16): list(a)) for n in (0xFFFFFFF0, 0xFFFFFFF1, 0xFFFFFFFF)], observe={ALLOC: 2}),
    case("?NRealloc" + M + "SAPEAXPEAXKK@Z", "ptr", [
        after(12, lambda w, live, o=o, n=n: [run(w, NMALLOC, o, 0) if o else 0, n, 4])
        for o in (0, 1, 24, 0x100, 0x101, 0x800) for n in (0, 1, 24, 40, 0x100, 0x300, 0x200000)]),
    case("?NFree" + M + "SAXPEAX@Z", "void", [after(7, in_heaps(n)) for n in (0, 1, 16, 100, 256, 257, 5000)]),
    case("?NSize" + M + "SAKPEAX@Z", "u32", [after(7, in_heaps(n)) for n in (0, *BUCKETS, 257, 5000)]
         + [flagged(f) for f in range(8)]),
    case("?DoFree@CMemMngPrivate@@YAXPEAX@Z", "void", [after(7, in_heaps(n)) for n in (0, 16, 5000)]),
    case("?RegisterOutOfMemCallBack" + M + "SA_NP6AXIPEBD@Z_N@Z", "bool", [
        callbacks(e, f, last) for e in ((0, 0, 0, 0), (5, 0, 0, 0), (5, 6, 7, 0), (5, 6, 0, 8), (5, 6, 7, 8), (0, 6, 7, 8))
        for f in (0, 5, 6, 7, 8, 9) for last in (0, 1)]),
    case("?PhysicalAlloc" + M + "SAPEAXKKKPEAX_N1@Z", "ptr", [
        main_then(False, [n, a, 0, 0, 0, 0]) for n in (1, 256, 5000) for a in (0, 16, 17, 32, 4096)]),
    case("?PhysicalFree" + M + "SAXPEAX_N@Z", "void", [
        after(7, lambda w, live, n=n, low=low: in_heaps(n)(w, live) + [low]) for n, low in
        ((16, 0), (256, 0), (5000, 0), (5000, 1))]),
    case("?MallocAligned" + LOW + "YAPEAXKK@Z", "ptr", [
        main_then(False, [n, a]) for n in (1, 5000) for a in (0, 8, 16, 17, 256)]),
    case("?Free" + LOW + "YAXPEAX@Z", "void", [after(7, in_heaps(n)) for n in (0, 5000)]),
    case("?MSize" + LOW + "YAIPEAX@Z", "u32", [after(7, in_heaps(n)) for n in (0, 5000)] + [flagged(f) for f in range(8)]),

    case("?CreateHeapBuffer" + F + "QEAAXK@Z", "void", [
        with_heap(lambda w, h, n=n: [h, n], buffer=b) for n in (0, 14, 15, 0xFE, 0xFF, 0x100, 0x8000) for b in (True, False)]),
    case("?NewFrame" + F + "QEAAXK@Z", "void", [with_heap(lambda w, h: [h, 0x8000], **o) for o in NEW_FRAMES]),
    case("?CreateHeap" + F + "SAPEAV1@XZ", "ptr", [main_then(False, []), main_then(True, [])]),
    case("?DeInit" + F + "SAXXZ", "void", [heaps(n) for n in range(5)]),
    case("?DeInitFrameAlloc" + M + "SAXXZ", "void", [heaps(2)]),
    case("?InitFrameAlloc" + M + "SA_NXZ", "bool", [[]]),
    case("?Alloc" + F + "QEAAPEAXK@Z", "ptr", [
        with_heap(lambda w, h, n=n: [h, n], used=u, peak=p, active=a, buffer=b)
        for n in (0, 1, 16, 17, 0xFE0, 0x3FD0, 0x3FE0) for u, p in ((0, None), (0x40, 0x40), (0x3000, 0x3FF0), (0x40, 0x2000))
        for a, b in ((1, True), (0, True), (1, False))]),
    case("?Free" + F + "QEAAXPEAX@Z", "void", [in_frame(p, free=f, method=True) for p, f in FRAME_FREES]
         + [in_frame(PICKS[6], method=True, thread=False)]),
    case("?ReallocInMainHeap" + F + "QEAAPEAXPEAX@Z", "ptr", [
        in_frame(PICKS[i], sizes=s, free=f, method=True) for i in range(3) for f in ((), (0, 1), (2,), (1,))
        for s in ((0x10, 0x40, 0x100), (0x200, 0, 0x110))]),
    case("?NewFrame" + M + "SAXK@Z", "void", [new_frame(i, h) for i in (0, 1) for h in (0, 1)]),
    case("?FrameAlloc" + M + "SAPEAXI@Z", "ptr", [main_then(t, [n]) for t in (0, 1) for n in (0, 1, 24, 0x101, 0x5000)]),
    case("?FrameFree" + M + "SAXPEAX@Z", "void", [in_frame(p, free=f) for p, f in FRAME_FREES]
         + [in_frame(lambda b, i=i: b["main"][i], thread=False) for i in (0, 1)] + [main_then(False, [0])]),
    case("?SetFrameAllocatorForCurrentThread" + M + "SAX_N@Z", "void", [
        with_heap(lambda w, h, e=e: [e], active=a, full=1, thread=t) for e in (0, 1) for a in (0, 1) for t in (True, False)]),
    case("?AddressOnStack" + M + "SA_NPEAX@Z", "bool", [[p] for p in (0, 0xFFFFF, 0x100000, 0x100001, 0x180000, 0x200000, 0x200001)]),
    case("?AddressInFrameAlloc" + M + "SA_NPEAX@Z", "bool", [in_frame(p, thread=t) for p in EDGES for t in (True, False)]
         + [with_heap(lambda w, h: [0x40], buffer=False)]),
    case("??0CFreeAllPool@@QEAA@IIIPEBD@Z", "ptr", [
        after(0, lambda w, live, a=a: [w.alloc(b"\xCC" * 0x50), *a, 0]) for a in ((0x40, 0, 4), (0x40, 3, 4), (0x1000, 2, 2))]),
    case("??1CFreeAllPool@@QEAA@XZ", "void", [with_pool(banks=n, size=s) for n in (0, 3) for s in (0x40, 0x200)]),
    case("?AcquireBank@CFreeAllPool@@QEAAPEAXXZ", "ptr", [
        with_pool(banks=n, size=s, counted=c) for n, c in ((0, 0), (2, 2), (0, 4), (0, 3), (0, 5)) for s in (0x40, 0x200)]),
    case("?DeleteFreeBanks@CFreeAllPool@@QEAAXI@Z", "void", [
        with_pool(lambda w, p, k=k: [p, k], banks=n) for n in (0, 1, 4) for k in (0, 1, 2, 9)]),
    case("??0CFreeAllAllocator@@QEAA@AEAVCFreeAllPool@@I@Z", "ptr", [with_pool(lambda w, p: [w.alloc(b"\xCC" * 0x38), p, 16])]),
    case("??1CFreeAllAllocator@@QEAA@XZ", "void", [with_pool(allocator(n, 40)) for n in (0, 2)]),
    case("?Grow@CFreeAllAllocator@@AEAAXXZ", "void", [with_pool(allocator(n, c), banks=b) for n, c in ((0, 8), (3, 8), (40, 40)) for b in (0, 1)]),
    case("?FreeAll@CFreeAllAllocator@@QEAAXXZ", "void", [with_pool(allocator(n), banks=b) for n in (0, 1, 3) for b in (0, 2, 3, 4)]),
    case("?ReallocInMainHeap" + M + "SAPEAXPEAX@Z", "ptr", [in_frame(p) for p in PICKS[:3] + [EDGES[-1], EDGES[-2]] + PICKS[3:6]]
         + [in_frame(PICKS[0], thread=False)]),
]
