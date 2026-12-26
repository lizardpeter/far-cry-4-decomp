"""code/core/serialization/binarynode.cpp, binarynode.h, binarynodecommongetters.inc.h, binarynodecommonsetters.inc.h"""
import struct

from serialization_common import (BINARY_NODE, CLASSES, ENCODED, F2, F3, F4, FILE, HEAP, I2, I3, MANAGED, NAMES, PRECISE,
                                  REAL, SCALARS, VECTORS, binary_node, block, count, crc, file_manager, getters,
                                  getting, ndfile, new_vector, number, raw, rng_for, serialization_id, text, tree,
                                  vec, vector, write_file)

N, ID = "@CBinaryNode@@", "AEBVCSerializationID@@"
FAKES = {**HEAP, **FILE}
KEYS = [*NAMES, "missing"]


def case(name, ret, inputs, fakes=None, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {**FAKES, **(fakes or {})}, "real": REAL, **more}


def on_node(make, n=30, **options):
    """Inputs over random trees: make(w, node address, tree, rng) gives the arguments after `this`."""
    def setup(seed):
        def build(w):
            rng = rng_for(seed)
            root = tree(rng, **{"depth": 2, **options})
            address = binary_node(w, root, rng.choice((0, 0, 3)))
            return [address, *make(w, address, root, rng)]
        return build
    return [setup(i) for i in range(n)]


def key(w, node, root, rng):
    """An attribute the node has, or not."""
    if root[1] and rng.random() < 0.6:
        return [serialization_id(w, rng.choice(list(root[1])))]
    return [serialization_id(w, rng.choice(KEYS))]


def child(w, node, root, rng):
    """One of its children, a null, or a stranger."""
    n = len(root[2])
    if n and rng.random() < 0.8:
        at = struct.unpack("<Q", w.read(node + 0x10, 8))[0]
        return [struct.unpack("<Q", w.read(at + 8 * rng.randrange(n), 8))[0]]
    return [0 if rng.random() < 0.3 else w.alloc(0x40)]


def child_tag(w, node, root, rng):
    if root[2] and rng.random() < 0.7:
        return [serialization_id(w, rng.choice(root[2])[0])]
    return [serialization_id(w, rng.choice(KEYS))]


def other(w, node, root, rng):
    return [binary_node(w, tree(rng, 2))]


def stranger(w, node, root, rng):
    return [serialization_id(w, rng.choice(KEYS)), binary_node(w, tree(rng, 2))]


# --- saving
def saves(*flags):
    out = []
    for seed in range(24):
        def setup(w, seed=seed):
            rng = rng_for(seed)
            root = tree(rng, 3, 3)
            start = rng.choice((0, 0, 0x33))
            return [binary_node(w, root), ndfile(w, bytes(start), 0 if seed % 3 else rng.randrange(1, 40), start),
                    *([rng.choice(flags)] if flags else [])]
        out.append(setup)
    return out


# --- loading
def load(files, fail=lambda rng, i: 0):
    def make(i, data):
        return lambda w: [binary_node(w, tree(rng_for(i), 1) if i % 4 == 0 else (0, {}, [])),
                          ndfile(w, data, fail(rng_for(i), i))]
    return [make(i, d) for i, d in enumerate(files)]


def with_strings(root):
    """The same with debug strings: each node's name after its id (flag 1)."""
    names = {crc(n): n.encode() for n in NAMES}

    def node(n):
        out = bytes([len(n[2])]) + struct.pack("<II", 0xBAD, len(names[n[0]])) + names[n[0]] + b"\0"
        return out + b"".join(map(node, n[2]))
    return struct.pack("<IHHII", 0x4643626E, 2, 1, 9, 9) + node(root)


# Shares a subtree and an attribute content: with every access to the file failing in turn, each check counts.
LEAF = (crc("A"), {crc("Pos"): b"0123456789"}, [])
SMALL = (crc("Entity"), {crc("Pos"): b"0123456789", crc("A"): b"abc"}, [LEAF, LEAF])
EACH = [lambda w, i=i: [binary_node(w, SMALL), ndfile(w, fail=i)] for i in range(1, 34)]
TREES = [tree(rng_for(1000 + i), 3, 3) for i in range(20)]
FILES = [write_file(t, bool(i % 4)) for i, t in enumerate(TREES)] + [with_strings(t) for t in TREES[:6]]
FILES += [b"", FILES[0][:3], FILES[0][:4], b"\0" * 40, struct.pack("<IH", 0x4643626E, 1) + bytes(30)]
BIG = (crc("A"), {i: struct.pack("<I", i) * 3 for i in range(300)}, [(i, {}, []) for i in range(300)])
FILES.append(write_file(BIG))
APPENDED = [write_file(TREES[i]) + write_file(TREES[i + 1]) for i in range(12)]
APPENDED += [write_file(TREES[1]) + bytes(20), write_file(TREES[2]) * 3]


def buffer(size):
    def setup(w):
        data = write_file(TREES[3]) if size is None else bytes(16)
        return [binary_node(w, (0, {}, [])), w.alloc(data), len(data) if size is None else size]
    return setup


def memory_file(r):
    """Noted and run: which bytes the file is over."""
    r.m.calls.append(("file", r.arg(1), r.arg(2), r.i32(3), r.i32(4)))
    return NotImplemented


def named(data, exists=True, fail=0, root=TREES[5]):
    def setup(w):
        file_manager(w, ndfile(w, data, fail) if exists else 0)
        return [binary_node(w, root), w.cstr("a/b.fcb")]
    return setup


def setting(make):
    """Inputs of a setter: an attribute the node has (inside or on the heap) or hasn't, and make(w, rng)'s arguments."""
    def inputs(w, node, root, rng):
        return [*key(w, node, root, rng), *make(w, rng)]
    return on_node(inputs, 30, depth=0)


def by_value(size):
    return lambda w, rng: [int.from_bytes(number(rng, size), "little")]


def by_reference(size):
    return lambda w, rng: [w.alloc(number(rng, size))]


S = f"?setAttr{N}UEAAX{ID}"
BY_TYPE = {t: (f"{t}", by_value(n)) for t, n in SCALARS} | {t: (f"AEB{t}", by_reference(n)) for t, n in CLASSES}
BY_TYPE["M"] = ("M", lambda w, rng: [("f", rng.uniform(-9, 9))])
ATTRIBUTES = [case(f"{S}{t}@Z", "void", setting(make)) for t, make in BY_TYPE.values()]
ATTRIBUTES += [case(f"{S}AEB{vec(t)}@Z", "void", setting(new_vector(n))) for t, n in VECTORS]
ATTRIBUTES += [case(f"?setAttrEncode64{N}UEAAX{ID}AEB{vec(t)}@Z", "void", setting(new_vector(n))) for t, n in ENCODED]
ATTRIBUTES += [case(f"?setAttrPrecise{N}UEAAX{ID}AEB{t}@Z", "void", setting(by_reference(n))) for t, n in PRECISE]
ATTRIBUTES += [case(f"??$setAttrVector@{t}{N}AEAAX{ID}AEB{vec(t)}@Z", "void", setting(new_vector(n)))
               for t, n in VECTORS]
ATTRIBUTES += [case(f"??$setAttrSizeof@{t}{N}AEAAX{ID}{t}@Z", "void", setting(BY_TYPE[t][1]))
               for t in [*(t for t, _ in SCALARS), "M"]]
# The two-component vectors are passed indirectly as well, even though they fit in one register.
ATTRIBUTES += [case(f"??$setAttrSizeof@{t}{N}AEAAX{ID}{t}@Z", "void", setting(by_reference(n)))
               for t, n in ((F2, 8), (I2, 8), (F3, 12), (I3, 12))]
ATTRIBUTES += [case(f"??$setAttrIntrinsic@{t}{N}AEAAX{ID}AEB{t}@Z", "void", setting(by_reference(n)))
               for t, n in CLASSES if t in (F4, "V?$Quaternion4@M@Gear@@", "U?$Matrix44_tpl@M@@")]
ATTRIBUTES += [case(f"??$setAttrCRC@{t}{N}AEAAX{ID}AEB{t}@Z", "void", setting(by_reference(n)))
               for t, n in CLASSES[-3:]]
ATTRIBUTES += [
    case(f"{S}AEBV?$ndStringBase@D@@@Z", "void",
         setting(lambda w, rng: [w.alloc(struct.pack("<Q", w.string(rng.choice((None, text(rng))))))])),
    case(f"{S}PEBD@Z", "void", setting(lambda w, rng: [w.cstr(text(rng))])),
    case(f"?setAttrEncode64{N}UEAAX{ID}PEBEK@Z", "void",
         setting(lambda w, rng: [w.alloc(rng.randbytes(40)), rng.randrange(40)])),
]


def plain(w, root, rng):
    return binary_node(w, root)


ATTRIBUTES += getters(N, case, plain)
for t, digit in (("K", 4), ("_K", 8)):
    ATTRIBUTES += [case(f"?setAttr_Hex@ISerializableNode@@UEAAX{ID}AEB{t}@Z", "void", setting(by_reference(digit))),
                   case(f"?getAttr_Hex@ISerializableNode@@UEBA_N{ID}AEA{t}@Z", "bool",
                        getting(raw(digit), block(), plain))]

DIGEST = lambda w, *a: [w.alloc(0x80), w.alloc(16)]  # noqa: E731  the context isn't used
CASES = [
    case(f"??0CBinaryNode@@QEAA@{ID}@Z", "ptr", [lambda w: [w.alloc(0x40), serialization_id(w, "Entity")]]),
    case("??0CBinaryNode@@QEAA@AEBV0@@Z", "ptr", [
        lambda w, s=s: [w.alloc(0x40), *s(w)] for s in on_node(lambda *a: [])]),
    case("??1CBinaryNode@@UEAA@XZ", "void", on_node(lambda *a: [])),
    case("??_GCBinaryNode@@UEAAPEAXI@Z", "ptr", on_node(lambda w, n, r, g: [g.randrange(2)], 9)),
    case(f"?clone{N}UEBA?AVSerializableNodeRef@@XZ", "ptr", on_node(lambda w, *a: [w.alloc(8)], 20)),
    case(f"?clonePtr{N}AEBAPEAV1@XZ", "ptr", on_node(lambda *a: [], 20)),
    case(f"?getChildCount{N}UEBAKXZ", "u32", on_node(lambda *a: [], 9)),
    case(f"?findChild{N}UEAAPEAVISerializableNode@@{ID}@Z", "ptr", on_node(child_tag)),
    case(f"?findChild{N}UEBAPEBVISerializableNode@@{ID}@Z", "ptr", on_node(child_tag)),
    case(f"?getChild{N}UEAAPEAVISerializableNode@@K@Z", "ptr", on_node(lambda w, n, r, g: [2], 20, wide=6)),
    case(f"?getChild{N}UEBAPEBVISerializableNode@@K@Z", "ptr", on_node(lambda w, n, r, g: [2], 20, wide=6)),
    case(f"?newChild{N}UEAAPEAV1@{ID}@Z", "ptr", on_node(child_tag)),
    case(f"?removeChild{N}UEAAXPEAVISerializableNode@@@Z", "void", on_node(child)),
    case(f"?removeAllChildren{N}UEAAXXZ", "void", on_node(lambda *a: [])),
    case(f"?getAttributesCount{N}UEBAKXZ", "u32", on_node(lambda *a: [], 9)),
    case(f"?removeAttr{N}UEAAX{ID}@Z", "void", on_node(key)),
    case(f"?removeAllAttributes{N}UEAAXXZ", "void", on_node(lambda *a: [])),
    case(f"?copyAttributes{N}QEAAXAEBV1@@Z", "void", on_node(other)),
    case(f"?CopyContentFrom{N}AEAAXAEBV1@@Z", "void", on_node(other)),
    case(f"?isTag{N}UEBA_N{ID}@Z", "bool", on_node(lambda w, n, r, g: [serialization_id(w, g.choice((r[0], 7)))], 9)),
    case(f"?getTag{N}UEBA?AVCSerializationID@@XZ", "ptr", on_node(lambda w, *a: [w.alloc(16)], 9)),
    case(f"?addChild{N}UEAAX{ID}PEBVISerializableNode@@@Z", "void", on_node(stranger)),
    case(f"?GetMagicNumber{N}SAKXZ", "u32", [[]]),
    case(f"?GetMemUsage{N}UEBAKXZ", "u32", on_node(lambda *a: [])),
    case(f"?GetNumNodesRecursive{N}AEBAKXZ", "u32", on_node(lambda *a: [])),
    case(f"?Cleanup{N}AEAAXXZ", "void", on_node(lambda *a: [])),
    case(f"?GetWrittenFileList{N}UEBAXAEBV?$ndStringBase@D@@AEA{vec('V?$ndStringBase@D@@')}@Z", "void",
         on_node(lambda w, n, r, g: [w.alloc(struct.pack("<Q", w.string("a.fcb"))),
                                     w.alloc(vector(w, [struct.pack("<Q", w.string("b"))], g.randrange(2)))], 9)),
    case(f"?New@CAttribute{N}AEAAXK@Z", "void", [
        lambda w, n=n: [w.alloc(b"\xCD" * 16), n] for n in (0, 1, 8, 9, 15, 16, 17, 0x100, 0x101, 5000)]),
    case(f"?Delete@CAttribute{N}AEAAXXZ", "void", [
        lambda w, n=n: [w.alloc(struct.pack("<IIQ", 5, n, w.alloc(bytes(n)) if n else 0))] for n in (0, 3, 8, 9, 99)]
        + [lambda w: [w.alloc(struct.pack("<IIQ", 5, 9, 0))]]),
    case(f"?ComputeHash{N}AEBAXAEAVCBinaryNodeSaveContext@@AEAUSMD5Digest@@@Z", "void", on_node(DIGEST)),
    case(f"?SaveToFile{N}UEBA_NPEAVIFile@@@Z", "bool", saves() + EACH),
    case(f"?SaveToFile{N}QEBA_NPEAVIFile@@_N@Z", "bool", saves(0, 0, 1)
         + [lambda w: [binary_node(w, BIG), ndfile(w), 1]]),
    case(f"?LoadFromFile{N}UEAA_NPEAVIFile@@@Z", "bool",
         load(FILES) + load(APPENDED) + load([write_file(LEAF) * 2] * 16, lambda rng, i: i)),
    case(f"?LoadBinaryPartFromFile{N}UEAA_NPEAVIFile@@@Z", "bool", load(FILES[:8] + APPENDED[:3])),
    case(f"?LoadRootFromFile{N}AEAA_NPEAVIFile@@@Z", "bool",
         load(FILES) + load([write_file(SMALL)] * 36, lambda rng, i: i)),
    {"name": f"?LoadFromBuffer{N}QEAAXPEBCK@Z", "ret": "void", "inputs": [buffer(n) for n in (0, 11, 12, None)],
     "fakes": {**HEAP, "??0CMemoryBufferFile@@QEAA@PEBX_KW4EAccessMode@0@W4EOwnershipMode@0@@Z": memory_file},
     "real": REAL},
    case(f"?SaveToFile{N}UEBA_NPEBD@Z", "bool", [named(b""), named(b"", False), named(b"", True, 9)], MANAGED),
    case(f"?AppendToFileAsChild{N}UEBA_NPEBD@Z", "bool",
         [named(b""), named(b"before"), named(b"", False), named(b"", True, 9)], MANAGED),
    case(f"?LoadFromFile{N}UEAA_NPEBD@Z", "bool",
         [named(f, e, 0, (0, {}, [])) for f, e in ((FILES[4], True), (b"", False), (FILES[4][:3], True))], MANAGED),
    *ATTRIBUTES,
]
assert count(BIG) == 301 and BINARY_NODE
