"""P0065, P0069: the heap for blocks over 256 bytes, and frees of another thread's frame blocks."""
import struct

LOW = "@MemMngLowLevelAlloc@@"
state = {}


def heap_alloc(r):
    r.m.calls.append(("HeapAlloc", r.arg(0), r.arg(2)))
    if state.get("fail", 0) > sum(c[0] == "HeapAlloc" for c in r.m.calls) - 1:
        return 0
    return r.alloc(r.arg(2)) + state.get("offset", 0)


def log(name, count, result=1):
    def model(r):
        r.m.calls.append((name, *(r.arg(i) for i in range(count))))
        return result
    return model


CALLBACK = 0x181CCBA60  # stands for a registered callback
IMPORTS = {"HeapCreate": log("HeapCreate", 3, 0x4E0000), "HeapAlloc": heap_alloc, "HeapFree": log("HeapFree", 3),
           **{n: log("lock", 0) for n in ("EnterCriticalSection", "LeaveCriticalSection")},
           "InitializeCriticalSectionAndSpinCount": log("InitCS", 2), "InitializeCriticalSection": log("InitCS", 1)}


def allocation(size, align, fail=0, offset=0):
    def setup(w):
        state.update(fail=fail, offset=offset)
        w.u64(w.va("aOutOfMemCB") + 8, CALLBACK)
        return [size, align]
    return setup


def allocate(call):
    for size in (257, 4096, 0xFFFFFFF0):
        if size < 1 << 20:
            for align in (1, 16, 64, 256, 4096):
                for offset in (0, 16, 48):
                    p = call(allocation(size, align, offset=offset))
                    asked = call.observed[0][2]
                    base = 0x10000100 + offset
                    assert p % max(align, 16) == 0 and p >= base + 16 and p + size <= base + asked, f"{size}, {align}: {p:X}"
                    at = p - 0x10000000 - 16
                    assert struct.unpack_from("<QI", call.heap, at) == (base, size)
                    assert not any(c[0] == "lock" for c in call.observed), "no lock of the game's"
        else:
            assert call(allocation(size, 16, fail=2)) == 0 and call.observed[0][2] == size + 16, "the size must not wrap"
    assert call(allocation(1000, 16, fail=1)) != 0, "a second try after the callbacks"
    assert [c[0] for c in call.observed] == ["HeapAlloc", "callback", "HeapAlloc"] and call.observed[1][1] == 1000
    assert call(allocation(1000, 16, fail=2)) == 0


def block(mark=0x34434658, null=False):
    return lambda w: [0 if null else w.alloc(struct.pack("<QII", 0xBA5E, 777, mark) + bytes(777)) + 16]


def free(call):
    call(block())
    assert call.observed == [("HeapFree", 0, 0, 0xBA5E)], call.observed
    assert struct.unpack_from("<I", call.heap, 0x10C)[0] != 0x34434658, "a second free should be noticed"
    for bad in (0x44454546, 0):
        call(block(bad))
        assert not call.observed, "it isn't a block"
    call(block(null=True))
    assert not call.observed


def size(call):
    assert call(block()) == 777 and not call.observed, "no lock"
    assert call(block(null=True)) == call(block(0)) == 0


def init(call):
    call([])
    assert ("HeapCreate", 0, 0, 0) in call.observed


# --- frame heaps
def heaps(own, other, freed):
    """Two threads' frame heaps, `own` first in the call. `freed`: (0 own, 1 the other's, 2 neither, index of the block)."""
    def setup(w):
        made, blocks = [], []
        for count in (own, other):
            ram = w.alloc(bytes(0x400))
            va = w.alloc(bytes(0x28))
            at, before, here = ram, 0, []
            for _ in range(count):
                w.write(at, struct.pack("<IIQQ", 0x20, 0, at + 0x40, before))
                here.append(at + 0x20)
                before, at = at, at + 0x40
            w.u64(at + 0x10, before)
            w.write(va, struct.pack("<QIIQQQ", 0, 2 | 0x400 << 2, 0, at, ram, at))
            made.append(va)
            blocks.append(here)
        w.u64(made[0], made[1])
        w.u64(w.va("?m_heap@CMemFrameHeap@@0PEAV1@EA"), made[0])
        section = w.alloc(bytes(0x30))
        w.u64(section, section + 8)
        w.u64(w.va("?pcsMemMngFrame@CMemMng@@2PEAVCCritSection@@EA"), section)
        return [made[0], w.alloc(bytes(0x40)) if freed[0] == 2 else blocks[freed[0]][freed[1]]]
    return setup


def frame_free(call):
    def difference(item, original=False):
        call(item, original)
        after = call.heap
        call(heaps(2, 2, (2, 0)), original)  # touches neither heap
        return sum(a != b for a, b in zip(after[:0x8A0], call.heap[:0x8A0]))
    assert difference(heaps(2, 2, (1, 0)), original=True), "the original should mark another thread's block"
    assert not difference(heaps(2, 2, (1, 0)))
    call(heaps(2, 2, (1, 1)))
    assert not any(c[0] == "DoFree" for c in call.observed), "it isn't the main heap's either"
    call(heaps(1, 1, (2, 0)))
    names = [c[0] for c in call.observed]
    assert names == ["lock", "lock", "DoFree"], f"found out under the lock, freed outside it: {names}"


CASES = [
    {"name": "?Init" + LOW + "YAXXZ", "ret": "void", "check": init, "imports": IMPORTS, "fakes": {"atexit": lambda r: 0}},
    {"name": "?MallocAligned" + LOW + "YAPEAXKK@Z", "ret": "ptr", "check": allocate, "imports": IMPORTS,
     "fakes": {CALLBACK: log("callback", 1)}},
    {"name": "?Free" + LOW + "YAXPEAX@Z", "ret": "void", "check": free, "imports": IMPORTS},
    {"name": "?MSize" + LOW + "YAIPEAX@Z", "ret": "u32", "check": size, "imports": IMPORTS},
    {"name": "?Free@CMemFrameHeap@@QEAAXPEAX@Z", "ret": "void", "check": frame_free, "imports": IMPORTS,
     "fakes": {"?DoFree@CMemMngPrivate@@YAXPEAX@Z": log("DoFree", 1)},
     "same": [heaps(3, 0, (0, 0)), heaps(3, 0, (0, 2)), heaps(3, 1, (0, 1)), heaps(1, 0, (0, 0))]},
]
