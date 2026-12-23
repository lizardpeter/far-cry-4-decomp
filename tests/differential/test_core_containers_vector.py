"""code/core/containers/vector.cpp"""
import random
import struct

rng = random.Random(5)
H = "@ndVectorHelper@@"
TABLE = ["?CallDestructRange" + H + "UEAAXPEAX0@Z", "?CallMoveToNewRange" + H + "UEAAPEAXPEAX00@Z",
         "?CallMoveToNewRangeBackward" + H + "UEAAPEAXPEAX00@Z", "?CallMoveToRange" + H + "UEAAPEAXPEAX00@Z"]
BUCKETS = "?s_initialized@MemMngBucketAllocator@@0_NA"
LOOKUP = "?BucketSizeListLookUp@MemMngBucketAllocator@@0PAEA"


def helper(w, size, count, capacity, external=0, small=False, null=False, stack=False):
    """A helper over a vector of `count` random elements; returns (helper, data)."""
    data = 0 if null else w.alloc(rng.randbytes(size * count) + bytes(size * (capacity - count)))
    vector = w.alloc(struct.pack("<QII", data, count, capacity << 6 | external))
    table = w.alloc(b"".join(struct.pack("<Q", w.va(n)) for n in TABLE))
    owner = 0x1F0000 if stack else vector  # a container on the stack takes its memory from the frame heap
    tracker = (vector + 8, 0) if small else (0, vector + 8)
    return w.alloc(struct.pack("<QQQQQQ", table, vector, owner, *tracker, size)), data


def buckets(w):
    w.u8(w.va(BUCKETS), 1)
    w.write(w.va(LOOKUP), bytes(min(i // 4, 12) for i in range(64)))


def ranged(seed, extra):
    """The helper, an element position, a count and `extra` arguments."""
    def setup(w):
        rng.seed(seed)
        size, count = rng.choice((1, 4, 8, 24, 40)), rng.randrange(0, 20)
        capacity = count + rng.choice((0, 0, 1, 7, 30))
        if rng.random() < 0.5:
            buckets(w)
        null = count == 0 and rng.random() < 0.5
        h, data = helper(w, size, count, 0 if null else capacity, rng.random() < 0.2, rng.random() < 0.3, null,
                         rng.random() < 0.2)
        at = rng.randrange(count + 1)
        n = rng.randrange(0, 12) if extra else rng.randrange(0, count - at + 1)
        return [h, data + size * at, n, *extra]
    return setup


def whole(seed, *args):
    def setup(w):
        rng.seed(seed)
        size, count = rng.choice((1, 4, 8, 24)), rng.randrange(0, 20)
        h, _ = helper(w, size, count, count + rng.randrange(5), rng.random() < 0.3, rng.random() < 0.3,
                      count == 0 and rng.random() < 0.5, rng.random() < 0.2)
        return [h, *(count, count + rng.choice((0, 1, 9)) if rng.random() < 0.8 else 0, 8)] if args else [h]
    return setup


def expand(seed):
    def setup(w):
        rng.seed(seed)
        if rng.random() < 0.7:
            buckets(w)
        h, _ = helper(w, rng.choice((1, 4, 8, 12, 24, 40, 300)), 1, 1)
        return [h, rng.randrange(0, rng.choice((3, 20, 70, 5000))), rng.randrange(0, rng.choice((2, 40)))]
    return setup


def moves(count_form, this=False, backward=False):
    out = []
    for i in range(60):
        def setup(w, i=i):
            rng.seed(i)
            n = rng.randrange(0, 200)
            block = w.alloc(rng.randbytes(700))
            first = block + rng.randrange(0, 300)
            # memcpy's ranges don't overlap; memmove's may
            to = w.alloc(500) if this is None else block + rng.randrange(0, 300)
            args = [first, n if count_form else first + n, to + (n if backward else 0)]
            return [w.alloc(8), *args] if this else args
        out.append(setup)
    return out


CASES = [
    {"name": "?Copy@Memory@@SAPEAXPEBX0PEAX@Z", "ret": "ptr", "inputs": moves(False, None)},
    {"name": "?Copy@Memory@@SAPEAXPEBX_KPEAX@Z", "ret": "ptr", "inputs": moves(True, None)},
    {"name": "?Move@Memory@@SAPEAXPEBX0PEAX@Z", "ret": "ptr", "inputs": moves(False)},
    {"name": "?Move@Memory@@SAPEAXPEBX_KPEAX@Z", "ret": "ptr", "inputs": moves(True)},
    {"name": TABLE[0], "ret": "void", "inputs": moves(False, True)},
    {"name": TABLE[1], "ret": "ptr", "inputs": moves(False, True)},
    {"name": TABLE[2], "ret": "ptr", "inputs": moves(False, True, True)},
    {"name": TABLE[3], "ret": "ptr", "inputs": moves(False, True)},
    {"name": "?CallExpandBy" + H + "QEAA_K_K0@Z", "ret": "u64", "inputs": [expand(i) for i in range(400)]},
    {"name": "?MoreItems" + H + "QEAAPEAEPEAE_K1@Z", "ret": "ptr", "inputs": [ranged(i, (8,)) for i in range(400)]},
    {"name": "?LessItemsCopy" + H + "QEAAPEAEPEAE_K@Z", "ret": "ptr", "inputs": [ranged(i, ()) for i in range(300)],
     "observe": {TABLE[0]: 3}},
    {"name": "?LessItemsSwap" + H + "QEAAPEAEPEAE_K@Z", "ret": "ptr", "inputs": [ranged(i, ()) for i in range(300)],
     "observe": {TABLE[0]: 3}},
    {"name": "?Free" + H + "QEAAXXZ", "ret": "void", "inputs": [whole(i) for i in range(100)],
     "observe": {TABLE[0]: 3}},
    {"name": "?ResizeBuffer" + H + "QEAAX_K00@Z", "ret": "void", "inputs": [whole(i, 1) for i in range(200)]},
]
