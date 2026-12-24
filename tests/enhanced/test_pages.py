"""P0120: the pages of small blocks"""
import random

import test_core_mem as mem
from session import Session

SYSTEM = ("VirtualAlloc", "VirtualFree")


def system_calls(s):
    return [c[:2] for c in s.m.calls if c[0] in SYSTEM]


def pages(call):
    with Session(call) as s:
        s.m.reset()
        base = mem.boot(s.w, pages=80)
        start = lambda va: (va - base) // mem.PAGE  # noqa: E731
        info = lambda va: s.m.read(s.w.va("ms_PageMapping") + start(va), 1)[0]  # noqa: E731
        take = lambda bucket: s.run(mem.ALLOC_PAGE, [bucket], "u64")  # noqa: E731

        def give(va):
            s.run(mem.FREE_PAGE, [va])
        held = [take(b % 16) for b in range(80)]
        assert len(set(held)) == 80 and all(held) and take(1) == 0, "80 pages, each once"
        assert [info(p) for p in held] == [b % 16 for b in range(80)]
        calls = []
        for p in held:
            give(p)
            calls += system_calls(s)
        # one stays with each of the 16 sizes, 64 stay ready
        assert calls == [], f"pages go back to Windows: {calls}"
        assert sum(info(p) != 0xFF for p in held) == 16

        rng, live, count = random.Random(2), [], 0
        for _ in range(1500):  # a load that swings: Windows isn't asked again
            if live and rng.random() < 0.5:
                give(live.pop(rng.randrange(len(live))))
            elif p := take(rng.randrange(16)):
                assert p not in live, "a page is given out twice"
                live.append(p)
            count += len(system_calls(s))
        assert count == 0, f"{count} system calls"

        # more than are kept ready
        s.m.reset()
        mem.boot(s.w, pages=100)
        held = [take(3) for _ in range(100)]
        calls = []
        for p in held:
            give(p)
            calls += system_calls(s)
        assert len(calls) == 100 - 1 - 64 and all(c[0] == "VirtualFree" for c in calls), f"{len(calls)} are given back"
        assert sorted(filter(None, (take(3) for _ in range(101)))) == sorted(held), "a page is lost"


def original_swings(call):
    """For comparison: a block size that goes over the edge of two pages"""
    with Session(call) as s:
        for original, want in ((True, 1), (False, 0)):
            s.m.reset()
            mem.boot(s.w)
            a, b = (s.run(mem.ALLOC_PAGE, [2], "u64", original=original) for _ in range(2))
            s.run(mem.FREE_PAGE, [a], original=original)
            s.run(mem.FREE_PAGE, [b], original=original)
            assert len(system_calls(s)) == want


def no_memory(call):
    """Windows refuses: the page isn't used, and isn't lost"""
    refuse = [True]
    m = call.machine
    m.use(mem.FAKES, None, {**mem.IMPORTS, "VirtualAlloc": lambda r: 0 if refuse[0] else r.arg(0)}, mem.REAL)
    with Session(call) as s:
        mem.boot(s.w, pages=1)
        assert s.run(mem.ALLOC_PAGE, [2], "u64") == 0, "a page without memory is given out"
        refuse[0] = False
        assert s.run(mem.ALLOC_PAGE, [2], "u64") != 0


def case(name, check, same):
    c = next(c for c in mem.CASES if c["name"] == name)
    return {**c, "same": same, "check": check}


CASES = [case(mem.ALLOC_PAGE, pages, [mem.alloc_page(3, cached=True), mem.alloc_page(3, full=True)]),
         case(mem.ALLOC_PAGE, no_memory, []),
         case(mem.FREE_PAGE, original_swings, [mem.free_page(False)])]
