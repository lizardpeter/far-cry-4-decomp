"""XML and binary-node accessors, node lifetimes and callback dispatch."""
import struct

from serialization_common import HEAP, REAL, crc, read_only_index, serialization_id, write_file
from test_core_serialization_readonlybinarynode import FILES, holder
from test_core_xml_node import DOCS, HEAP as XML_HEAP, IMPORTS, LEAF, TREES, make, parser
from test_engineservices_budgettimer import b, budget
from test_engineservices_job import sync
from test_hid_controls import FAKES as HID_FAKES, VTABLE, client


def xml_attr(content, old):
    """The wrapper must pass the index node, key and output to the existing getter."""
    def setup(w):
        attrs = {crc("name"): b"other"}
        if content is not None:
            attrs[crc("doc")] = content
        current = make(w, LEAF, old) if old else 0
        node = holder(w, write_file((1, attrs, [])))
        return [node, serialization_id(w, "doc"), w.alloc(struct.pack("<Q", current))]
    return setup


XML = "@@UEBA_NAEBVCSerializationID@@AEAVXmlNodeRef@@@Z"
XMLS = [None, b"<a/>\0", b"<doc><x key='val'/></doc>\0", b"<bad>\0", *DOCS]
NODES = [lambda w, t=t: [make(w, t)] for t in TREES]
ERRORS = [None, b"", b"invalid XML", b"\xff\x81", b"a" * 513]
CASES = [
    {"name": "?getContent@CXmlNode@@UEBAPEBDXZ", "ret": "ptr", "inputs": NODES},
    {"name": "?getTag@CXmlNode@@UEBAPEBDXZ", "ret": "ptr", "inputs": [*NODES, [bytes(0x40)]]},
    {"name": "?SizeOf@CXmlNode@@UEBAKXZ", "ret": "u32", "inputs": NODES},
    {"name": "?getErrorString@XmlParser@@UEBAPEBDXZ", "ret": "ptr",
     "inputs": [lambda w, s=s: [parser(w, s)] for s in ERRORS]},
    {"name": "?getAttr@CReadOnlyBinaryNode" + XML, "ret": "bool",
     "inputs": [xml_attr(content, old) for content in XMLS for old in (0, 1, 3)],
     "fakes": XML_HEAP, "imports": IMPORTS, "observe": {"?getAttr@CReadOnlyBinaryNode_Fake" + XML: 3}},
]


def text_node(which, delete, children):
    """Each list link owns an embedded CTextNode at +0x10 with two XML references."""
    def setup(w):
        def fill(p, refs, count):
            node = make(w, LEAF, 2) if refs else 0
            head = p + 0x10
            links = [head, *(w.alloc(0x50) for _ in range(count)), head]
            w.write(p, struct.pack("<8Q", w.va("??_7CTextNode@@6B@"), 0, links[-2], links[1], count, 0,
                                   node if refs & 1 else 0, node if refs & 2 else 0))
            for before, link, after in zip(links, links[1:], links[2:]):
                w.write(link, struct.pack("<QQ", before, after))
                fill(link + 0x10, 3, 0)

        obj = w.alloc(0x40)
        fill(obj, which, children)
        return [obj, delete]
    return setup


def ref_counted(w, refs):
    return w.alloc(struct.pack("<QII", w.va("??_7CRefCounted@@6B@"), refs, 0xC0FFEE))


def virtual_delete(w, seed):
    obj = ref_counted(w, seed)
    w.u64(obj, w.alloc(struct.pack("<Q", DELETE)))
    return [obj]


# Stand in for the most-derived object's virtual deleting destructor.
DELETE = 0x5FF710
CASES += [
    {"name": "?DeleteRefCounted@CRefCounted@@MEAAXXZ", "ret": "void",
     "inputs": [[0]] + [lambda w, n=n: virtual_delete(w, n) for n in (0, 1, 2, 0xFFFFFFFF)],
     "fakes": {DELETE: lambda r: r.arg(0)}, "observe": {DELETE: 2}},
    {"name": "??_GCRefCounted@@UEAAPEAXI@Z", "ret": "ptr", "fakes": HEAP, "real": REAL,
     "inputs": [lambda w, n=n, d=d: [ref_counted(w, n), d] for n in (0, 1, 2, 0xFFFFFFFF) for d in (0, 1)]},
    {"name": "??_GCReadOnlyBinaryNode_Fake@@UEAAPEAXI@Z", "ret": "ptr", "fakes": HEAP, "real": REAL,
     "inputs": [lambda w, f=f, d=d: [read_only_index(w, f)[0], d] for f in FILES[:8] for d in (0, 1)]},
    {"name": "??_GCTextNode@@UEAAPEAXI@Z", "ret": "ptr", "fakes": {**HEAP, **XML_HEAP}, "real": REAL,
     "inputs": [text_node(i, d, n) for i in range(4) for d in (0, 1) for n in (0, 1, 4)]},
]


def null_input(w):
    client(w)
    return w.alloc(VTABLE(w, "NullInput"))


# A Shears thunk takes the object as a parameter. The stored object and the one passed may differ.
FIBER = "?IsOnFiber@CBudgetTimer@@QEBA_NXZ"


DONE = "?AreAllTaskDone@LTSync@Shears@Gear@@QEAA_NXZ"
RETURN = "?FiberReturnToEngine@CBudgetTimer@@AEAA_NXZ"


def thunk(signature, name):
    def setup(active):
        def build(w):
            def obj(state):
                return sync(w, state) if name == DONE else budget(w, onfiber=state)
            target, other = obj(active), obj(1 - active)
            return [w.alloc(struct.pack("<QQQ", w.here(name), 0, other)), target]
        return build

    symbol = f"??$thunkMember@P8{signature}@@?$ShearsFunctorR@_N@Shears@Gear@@CA_NAEBVBaseShearsFunctor@12@PEAX@Z"
    return {"name": symbol, "ret": "bool", "observe": {name: 1}, "inputs": [setup(0), setup(1)]}


CASES += [
    {"name": "?GetControlValue@NullInput@Controls@HID@@UEAAMXZ", "ret": "float", "inputs": [lambda w: [null_input(w)]]},
    {"name": "??1NullInput@Controls@HID@@UEAA@XZ", "ret": "void", "inputs": [lambda w: [null_input(w)]]},
    {"name": "??_GNullInput@Controls@HID@@UEAAPEAXI@Z", "ret": "ptr", "fakes": HID_FAKES,
     "inputs": [lambda w, d=d: [null_input(w), d] for d in (0, 1)]},
    {"name": FIBER, "ret": "bool", "inputs": [b(onfiber=o, task=t, force=f)
                                               for o in (0, 1) for t in (0, 1, 0xFFFFFFFF) for f in (0, 1, 2)]},
    thunk("CBudgetTimer@@EBA_NXZV1", FIBER),
    thunk("CBudgetTimer@@EAA_NXZV1", RETURN),
    thunk("LTSync@Shears@Gear@@EAA_NXZV123", DONE),
]
