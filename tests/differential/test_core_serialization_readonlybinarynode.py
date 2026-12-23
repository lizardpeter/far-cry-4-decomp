"""code/core/serialization/readonlybinarynode.cpp, and BuildNode in binarynodeutil.cpp"""
import struct

from serialization_common import (FILE, HEAP, MANAGED, NAMES, REAL, crc, file_manager, getters, ndfile, random_cache,
                                  read_only_index, rng_for, serialization_id, tree, write_file)

N, FAKE, ID = "@CReadOnlyBinaryNode@@", "@CReadOnlyBinaryNode_Fake@@", "AEBVCSerializationID@@"
SIZE = "?NSize@CMemMng@@SAKPEAX@Z"
FAKES = {**HEAP, **FILE, SIZE: lambda r: r.m.sizes.get(r.arg(0), 0)}
LIST = "PEAV?$ndVector@PEAVCReadOnlyBinaryNode_Fake@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
GRID = {crc(n): bytes(range(i, i * 9)) for i, n in enumerate(NAMES)}


def case(name, ret, inputs, fakes=None):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {**FAKES, **(fakes or {})}, "real": REAL}


def index_of(w, root, rng):
    return read_only_index(w, write_file(root, rng.random() < 0.7), random_cache(rng))[0]


def holder(w, data, cache=lambda n: (0, 0)):
    """A loaded CReadOnlyBinaryNode."""
    index, base, end = read_only_index(w, data, cache)
    return w.alloc(struct.pack("<QQQQQQ", w.va("??_7CReadOnlyBinaryNode@@6B@"), 0, index, base, end, 0))


def holder_of(w, root, rng):
    return holder(w, write_file(root, rng.random() < 0.7), random_cache(rng))


def tag(w, root, rng):
    """A child's tag, the node's own, or another's."""
    known = [c[0] for c in root[2]] + [root[0]]
    return [serialization_id(w, rng.choice(known) if rng.random() < 0.7 else rng.choice(NAMES))]


def on(make, *arguments, n=30, wide=4):
    def setup(seed):
        def build(w):
            rng = rng_for(seed)
            root = tree(rng, 2, wide)
            return [make(w, root, rng), *(x for a in arguments for x in a(w, root, rng))]
        return build
    return [setup(i) for i in range(n)]


def room(size):
    return lambda w, root, rng: [w.alloc(size)]


def third(w, root, rng):
    return [2]


def flag(w, root, rng):
    return [0]


MANY = (crc("A"), {i: struct.pack("<I", i) * 3 for i in range(300)}, [(i, {}, []) for i in range(300)])
LONG = (crc("A"), {1: b"x" * 700, 2: b"x" * 700}, [(7, {3: b"x" * 700}, [])])
TREES = [tree(rng_for(500 + i), 3, 3) for i in range(24)] + [MANY, LONG, (5, {}, [])]
FILES = [write_file(t, bool(i % 4)) for i, t in enumerate(TREES)]
FLAT = [(crc("A"), {1: b"12345678"}, [(i, {2: b"12345678"}, []) for i in range(n)]) for n in range(4)]
STRINGS = struct.pack("<IHHII", 0x4643626E, 2, 1, 2, 1) + (
    b"\1" + struct.pack("<II", 1, 6) + b"Entity" + b"\1" + struct.pack("<I", 9) + b"\2xy"
    + b"\0" + struct.pack("<II", 1, 3) + b"Pos" + b"\0")
BAD = [b"\0" * 40, struct.pack("<IH", 0x4643626E, 1) + bytes(30), struct.pack("<IHH", 0x4643626E, 2, 0) + bytes(20)]
BROKEN = [write_file(FLAT[1]) + bytes(8), write_file(FLAT[1]) + bytes(20), write_file(FLAT[2]) * 2 + bytes(20)]


def comparable(data, extra):
    """Whether what the extra children overwrite (the links of the nodes after the root) is left alone or entirely
    overwritten: half a vtable pointer can't be compared."""
    links = struct.unpack_from("<I", data, 12)[0]
    flat_or_even = links == data[16] or links % 2 == 0  # the first of them starts a node, or fills a gap
    return links == 0 or flat_or_even and (links + extra) % 2 == 0


def empty(w):
    return w.alloc(struct.pack("<QQQQQQ", w.va("??_7CReadOnlyBinaryNode@@6B@"), 0, 0, 0, 0, 0))


APPENDED = [write_file(FLAT[i]) + write_file(FLAT[j]) for i in (0, 1, 3) for j in range(4)]
APPENDED += [f + g + write_file(FLAT[1]) for f, g in zip(FILES, FILES[1:]) if comparable(f, 2)][:9]


def parse(data, size=None, keep=1, extra=None):
    def setup(w):
        extras = 0
        if extra is not None:
            nodes = [struct.pack("<Q", read_only_index(w, write_file(FLAT[i]))[0]) for i in range(extra)]
            extras = w.alloc(w.vector(nodes))
        return [empty(w), w.alloc(data), len(data) if size is None else size, keep, extras]
    return setup


def loading(data, fail=0):
    return lambda w: [empty(w), ndfile(w, data, fail)]


def named(cls, data, exists=True, fail=0):
    def setup(w):
        file_manager(w, ndfile(w, data, fail) if exists else 0)
        node = empty(w) if data else (holder if cls == N else lambda w, d: read_only_index(w, d)[0])(w, FILES[3])
        return [node, w.cstr("a/b.fcb")]
    return setup


def several_roots(w):
    """A node loaded from a file with three roots."""
    node = holder(w, FILES[1])
    later = [struct.pack("<Q", read_only_index(w, FILES[i])[0]) for i in (2, 3)]
    w.u64(node + 0x28, w.alloc(w.vector([*later, struct.pack("<Q", 0)])))
    return [node]


def nothing(w):
    return [empty(w)]


def outputs(w, root, rng):
    return [w.alloc(8), w.alloc(8), 0]


def clone_target(w, root, rng):
    """Pointers to where the index and the data go."""
    return [w.alloc(struct.pack("<Q", w.alloc(0x2000))), w.alloc(struct.pack("<Q", w.alloc(0x4000))), 0]


def with_strings(w):
    base = w.alloc(STRINGS)
    index = w.alloc(struct.pack("<QQQIIQII", w.va("??_7CReadOnlyBinaryNode_Fake@@6B@"), 0, base + 17, 1, 0, 0, 0x30, 0)
                    + struct.pack("<QQQIIQ", w.va("??_7CReadOnlyBinaryNode_Fake@@6B@"), 0, base + 40, 0, 0, 0))
    return index


CASES = [
    case(f"?isTag{FAKE}UEBA_N{ID}@Z", "bool", on(index_of, tag)),
    case(f"?getTag{FAKE}UEBA?AVCSerializationID@@XZ", "ptr", on(index_of, room(16), n=5)),
    case(f"?getAttributesCount{FAKE}UEBAKXZ", "u32",
         on(index_of) + [lambda w: [index_of(w, MANY, rng_for(1))]]),
    case(f"?getChildCount{FAKE}UEBAKXZ", "u32", on(index_of)),
    case(f"?getChild{FAKE}UEBAPEBV1@K@Z", "ptr", on(index_of, third, wide=6)),
    case(f"?findChild{FAKE}UEBAPEBV1@{ID}@Z", "ptr", on(index_of, tag)),
    case(f"?GetMemUsage{FAKE}UEBAKXZ", "u32", on(index_of, n=1)),
    case(f"?LoadFromFile{FAKE}UEAA_NPEBD@Z", "bool", on(index_of, n=1)),
    case(f"?LoadFromFile{FAKE}UEAA_NPEAVIFile@@@Z", "bool", on(index_of, n=1)),
    case(f"?clone{FAKE}UEBA?AVSerializableNodeRef@@XZ", "ptr", on(index_of, room(8), n=20)
         + [lambda w, t=t: [read_only_index(w, write_file(t))[0], w.alloc(8)] for t in (MANY, LONG)]),
    case(f"?SaveToFile{FAKE}UEBA_NPEAVIFile@@@Z", "bool",
         on(index_of, lambda w, *a: [ndfile(w)], n=10) + on(index_of, lambda *a: [0], n=1)),
    case(f"?SaveToFile{FAKE}UEBA_NPEBD@Z", "bool", [named(FAKE, b""), named(FAKE, b"", False)], MANAGED),
    *getters(FAKE, case, index_of),

    case("??0CReadOnlyBinaryNode@@QEAA@XZ", "ptr", [lambda w: [w.alloc(b"\xCD" * 0x30)]]),
    case("??1CReadOnlyBinaryNode@@UEAA@XZ", "void", on(holder_of, n=5) + [several_roots, nothing]),
    case("??_GCReadOnlyBinaryNode@@UEAAPEAXI@Z", "ptr",
         on(holder_of, lambda w, root, rng: [rng.randrange(2)], n=6)),
    case(f"?getChildCount{N}UEBAKXZ", "u32", on(holder_of)),
    case(f"?getChild{N}UEBAPEBVISerializableNode@@K@Z", "ptr", on(holder_of, third, wide=6)),
    case(f"?findChild{N}UEBAPEBVISerializableNode@@{ID}@Z", "ptr", on(holder_of, tag)),
    case(f"?isTag{N}UEBA_N{ID}@Z", "bool", on(holder_of, tag)),
    case(f"?getTag{N}UEBA?AVCSerializationID@@XZ", "ptr", on(holder_of, room(16), n=5)),
    case(f"?getAttributesCount{N}UEBAKXZ", "u32", on(holder_of)),
    case(f"?GetBuffer{N}QEBAPEACXZ", "ptr", on(holder_of, n=2)),
    case(f"?GetDataSize{N}QEBAKXZ", "u32", on(holder_of, n=2)),
    case(f"?GetMemUsage{N}UEBAKXZ", "u32", on(holder_of, n=5)),
    case(f"?clone{N}UEBA?AVSerializableNodeRef@@XZ", "ptr", on(holder_of, room(8), n=20)),
    case(f"?SaveToFile{N}UEBA_NPEAVIFile@@@Z", "bool",
         on(holder_of, lambda w, *a: [ndfile(w)], n=5) + on(holder_of, lambda *a: [0], n=1)),
    case(f"?SaveToFile{N}UEBA_NPEBD@Z", "bool", [named(N, b""), named(N, b"", False)], MANAGED),
    case(f"?LoadFromFile{N}UEAA_NPEBD@Z", "bool",
         [named(N, FILES[4]), named(N, FILES[4], False), named(N, BAD[0])], MANAGED),
    case(f"?LoadFromBuffer{N}QEAAKPEACK_N{LIST}@Z", "u32",
         [parse(d) for d in FILES + BAD + [STRINGS]] + [parse(FILES[1], n) for n in (0, 15, 16)]
         + [parse(FILES[2], None, 0)] + [parse(write_file(FLAT[i]), None, i % 2, i) for i in range(4)]
         + [parse(f, None, 0, n) for f in FILES[:12] for n in range(4) if comparable(f, n)]),
    case(f"?LoadFromFile{N}UEAA_NPEAVIFile@@@Z", "bool",
         [loading(d) for d in FILES + BAD + APPENDED + BROKEN] + [loading(FILES[2], 1), lambda w: [empty(w), 0]]),
    case(f"?ComputeDataSizeForClone{N}CAXPEBVCReadOnlyBinaryNode_Fake@@AEAK1_N@Z", "void",
         on(index_of, outputs) + [lambda w, t=t: [read_only_index(w, write_file(t))[0], *outputs(w, 0, 0)]
                                  for t in (MANY, LONG)]
         + [lambda w: [with_strings(w), w.alloc(8), w.alloc(8), 1]]),
    case(f"?CloneFakeNode{N}CAXPEBVCReadOnlyBinaryNode_Fake@@AEAPEAV2@AEAPEAC_N@Z", "void",
         on(index_of, clone_target) + [lambda w: [with_strings(w), *clone_target(w, 0, 0)[:2], 1]]),
    *getters(N, case, holder_of),
    case("?AllocateFakeNodeMemory@@YA?AV?$SacPair@PEACK@Gear@@KKK@Z", "ptr",
         [lambda w, a=a: [w.alloc(16), *a] for a in ((1, 0, 0), (3, 7, 2), (300, 5, 0))]),
    case("?ConstructFakeNode@@YA?AV?$SacPair@PEBCPEAJ@Gear@@AEAPEACQEBCPEBC2KK@Z", "ptr",
         [lambda w, a=a: [w.alloc(16), w.alloc(struct.pack("<Q", w.alloc(b"\xCD" * 0x60))), 1, 2, 3, *a]
          for a in ((0, 0), (1, 0), (2, 3), (5, 1))]
         + [lambda w: [w.alloc(16), w.alloc(8), 1, 2, 3, 0, 0]]),
]
