"""CFreeAllAllocatorLockFree and what allocates from it."""
import struct

from test_core_mem import case, run, with_pool

A, R = "@CFreeAllAllocatorLockFree@@QEAA", "@CFreeAllAllocatorLockFreeRef@@QEAA"
race = {}


def allocator(last=lambda w, va: [va], used=0, memory=None):
    """An allocator that has taken `used` banks and has `memory` (current, end) left of the last."""
    def build(w, pool):
        va = w.alloc(bytes(0x60))
        race.clear()
        run(w, "??0" + A[1:] + "@AEAVCFreeAllPool@@I@Z", va, pool, 16)
        for _ in range(used):
            run(w, "?PushBack@CLockFreeQueueWord@@QEAAX_J@Z", va, run(w, "?NMalloc@CMemMng@@SAPEAXKK@Z", 0x200, 0), ret="void")
        w.u32(va + 0x20, used)
        if memory:
            w.write(va + 0x30, struct.pack("<QQ", *memory))
        return last(w, va)
    return build


def allocate(size, alignment, memory=None, lost=0, banks=2):
    """`lost`: how often another thread gets in between."""
    def last(w, va):
        ref = w.alloc(bytes(0x60))
        run(w, "?GetRef" + A + "?AVCFreeAllAllocatorLockFreeRef@@XZ", va, ref)
        race.update(at=va + 0x30, left=lost)
        return [ref, size, alignment]
    return with_pool(allocator(last, memory=memory), banks=banks)


def acquire(r):
    """While a thread fetches a bank another may change the memory: it does so `lost` times."""
    if race.get("left"):
        race["left"] -= 1
        r.write(race["at"], struct.pack("<QQ", 0x7000 + race["left"], 0x7008 + race["left"]))
    return NotImplemented


def queue_ref(r):
    """CLockFreeQueueWord::GetRef, with the padding behind the size defined."""
    q = r.arg(0)
    r.write(r.arg(1), struct.pack("<QQQII", q, q + 4, r.m.u64(q + 8), r.m.u64(q + 16) & 0xFFFFFFFF, 0))
    return r.arg(1)


CASES = [
    case("??0" + A[1:] + "@AEAVCFreeAllPool@@I@Z", "ptr", [with_pool(lambda w, p, a=a: [w.alloc(b"\xCC" * 0x60), p, a]) for a in (16, 64)]),
    case("??1" + A[1:] + "@XZ", "void", [with_pool(allocator(used=n)) for n in (0, 2)]),
    case("?FreeAll" + A + "XXZ", "void", [with_pool(allocator(used=n, memory=(1, 2)), banks=b) for n in (0, 1, 3) for b in (0, 2, 3, 4)]),
    case("?GetRef" + A + "?AVCFreeAllAllocatorLockFreeRef@@XZ", "ptr", [
        with_pool(allocator(lambda w, va: [va, w.alloc(b"\xCC" * 0x60)]))]),
    case("??0" + R[1:] + "@XZ", "ptr", [lambda w: [w.alloc(b"\xCC" * 0x60)]]),
    case("?Alloc" + R + "PEAX_KI@Z", "ptr", [
        allocate(s, a, m) for s in (0, 1, 24, 0x100, 0x200) for a in (1, 16, 64)
        for m in (None, (0x7001, 0x7100), (0x70F0, 0x7100), (0x7000, 0x7200))] + [
        allocate(24, 16, lost=n, banks=b) for n in (1, 2, 3) for b in (0, 1, 4)]),
]
CASES[3]["fakes"] = {**CASES[3]["fakes"], "?GetRef@CLockFreeQueueWord@@QEAA?AVCLockFreeQueueWordRef@@XZ": queue_ref}
CASES[5]["fakes"] = {**CASES[5]["fakes"], "?AcquireBank@CFreeAllPoolRef@@QEAAPEAXXZ": acquire,
                     "?GetRef@CLockFreeQueueWord@@QEAA?AVCLockFreeQueueWordRef@@XZ": queue_ref}
