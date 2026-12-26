"""The recursive binary-node readers and writers, including what they leave in their contexts."""
import struct

from serialization_common import FILE, HEAP, REAL, binary_node, ndfile, rng_for, tree, vector, write_file
from test_core_serialization_binarynode import BIG, LEAF, SMALL
from test_core_serialization_readonlybinarynode import STRINGS

CALLBACK = "?$CSimpleCallback6@V?$SacPair@PEBCPEAJ@Gear@@AEAPEACQEBCPEBCPEBC$$CBK$$CBK@@"
RESULT = "?AV?$SacPair@PEBCPEAJ@Gear@@AEAPEACQEBCPEBC2KK@Z"
CONSTRUCT = "?ConstructFakeNode@@YA" + RESULT
CALL = "?Call@ThisCallToCDecl@" + CALLBACK + "QEAA" + RESULT
BUILD = ("?BuildNode@binarynodeutils@@YAXAEAPEACAEAV?$ndVector@PEBCVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
         "QEBCAEAPEBC_NKAEBV" + CALLBACK + "@Z")
PREPARE = "?PrepareToSaveHeirarchy@CBinaryNode@@AEBAXAEAVCBinaryNodeSaveContext@@@Z"
SAVE = "?SaveToFile@CBinaryNode@@AEBA_NPEAVIFile@@_NAEAVCBinaryNodeSaveContext@@@Z"
LOAD = "?LoadFromFile@CBinaryNode@@AEAA_NPEAVIFile@@_NAEAVCBinaryNodeLoadContext@@@Z"


def construct(r):
    """Compare even arguments that ConstructFakeNode ignores. Its hidden result may be on the stack."""
    r.m.calls.append(("construct", r.arg(1), r.arg(2), r.arg(3), r.arg(4), r.i32(5), r.i32(6)))
    return NotImplemented


def pointer(w, value):
    return w.alloc(struct.pack("<Q", value))


def invoke(count, extra):
    def setup(w):
        raw = w.alloc(b"\xCD" * (0x28 + (count + extra) * 4 + 8))
        data = w.alloc(128)
        return [w.here(CONSTRUCT), w.alloc(b"\xCD" * 16), pointer(w, raw), data, data + 17, data + 21, count, extra]
    return setup


def build(data, extra, reserve):
    def setup(w):
        _, _, debug, count, links = struct.unpack_from("<IHHII", data)
        memory = w.alloc(b"\xCD" * ((count * 5 + links + extra) * 8))
        base = w.alloc(data + b"tail")
        unique = w.alloc(vector(w, [], count if reserve else 0))
        callback = w.alloc(struct.pack("<QQ", w.here(CONSTRUCT), w.here(CALL)))
        return [pointer(w, memory), unique, base, pointer(w, base + 16), debug, extra, callback]
    return setup


def context(w):
    # The map header is also its end iterator. Use the same initializer as the save path.
    ctx = w.alloc(0x40)
    w.m.call(w.va("?Init@SacRBTreeBase@Gear@@IEAAXXZ"), [ctx], "void")
    return ctx


def prepare(root, again):
    def setup(w):
        node, ctx = binary_node(w, root), context(w)
        if again:
            w.m.call(w.va(PREPARE), [node, ctx], "void")
        return [node, ctx]
    return setup


def save(root, graph, debug=0, fail=0):
    def setup(w):
        node, ctx = prepare(root, graph)(w)
        return [node, ndfile(w, b"header", fail, 6), debug, ctx]
    return setup


def load(data, reserve=0, fail=0):
    def setup(w):
        dest = binary_node(w, (0, {}, []))
        unique = w.alloc(vector(w, [], reserve))
        return [dest, ndfile(w, data, fail, 16), data[6], unique]
    return setup


def case(name, ret, inputs):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {**HEAP, **FILE, CONSTRUCT: construct}, "real": REAL}


# SMALL repeats a child and a payload. BIG has long counts for both children and attributes.
TREES = [LEAF, SMALL, *[tree(rng_for(i + 271), 3, 3) for i in range(24)]]
FILES = [write_file(t, share=i % 3 != 0) for i, t in enumerate(TREES)] + [STRINGS, write_file(BIG)]
CASES = [
    case(CALL, "ptr", [invoke(n, x) for n in (0, 1, 2, 7, 8, 254, 300) for x in (0, 1, 5)]),
    case(BUILD, "void", [build(data, i % 4, i % 2) for i, data in enumerate(FILES)]),
    case(PREPARE, "void", [prepare(t, i % 5 == 0) for i, t in enumerate(TREES)]),
    case(SAVE, "bool", [save(t, i % 2, i % 3 == 0) for i, t in enumerate(TREES)]
         + [save(BIG, False)] + [save(SMALL, True, fail=i) for i in range(1, 26)]),
    case(LOAD, "bool", [load(data, i % 5) for i, data in enumerate(FILES)]
         + [load(write_file(SMALL), fail=i) for i in range(1, 34)]),
]
