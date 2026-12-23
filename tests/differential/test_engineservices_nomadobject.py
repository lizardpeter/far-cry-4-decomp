"""code/engineservices/nomadobject"""
import random
import struct

from nomad_fakes import (FAKES, KEY, TEXT_NODE, active, child_of, crc, member, node_block, ui_wrapper, xml_block,
                         xml_ref)

rng = random.Random(20)
O, N, X, C = "VCNomadObject@@", "VISerializableNode@@", "AEBVXmlNodeRef@@", "@CNomadObjectDescriptor@@"
VECTOR = "V?$ndVector@PEAVCMemberBase@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
# the basic member types: code, size
TYPES = {"K": 4, "E": 1, "G": 2, "F": 2, "H": 4, "J": 4, "_K": 8, "M": 4, "_N": 1, "VCStringID@@": 4,
         "V?$ndVec_tpl@M$02@@": 12, "V?$ndStringBase@D@@": 8}
NAMES = ["fSpeed", "hidName", "x", "", "AlternateServerConfig", "b1", "b2", "b3", "b4", "b5", "nCount"]


def generic(code):
    return f"?$CGenericMember@{code}U?$GenericTypeHandler@{code}@@@@"


def value(w, code, size):
    """A value of the type, as bytes."""
    if "String" in code and "ID" not in code:
        return struct.pack("<Q", w.string(rng.choice([None, "", "abc", "a longer string value"])))
    return bytes([rng.randrange(2)]) if code == "_N" else rng.randbytes(size)


def basic(w, code, size, flags, parent_size=0x40):
    offset = rng.randrange(8, parent_size - 24) & ~7  # not over the vtable
    ui = ui_wrapper(w) if rng.random() < 0.6 else 0
    return offset, member(w, f"??_7{generic(code)}6B@", rng.choice(NAMES), flags, struct.pack("<IIQ", offset, 0, ui))


def member_case(code, size, method):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            flags = seed if seed < 32 else rng.randrange(64)
            offset, m = basic(w, code, size, flags)
            parent = bytearray(rng.randbytes(0x40))
            parent[offset:offset + size] = value(w, code, size)
            parent = w.alloc(parent)
            if method in ("Set", "Get"):
                return [m, parent, w.alloc(value(w, code, size) + bytes(8))]
            if method in ("Address", "Object", "Ui"):
                return [m, parent]
            return [m, parent, xml_ref(w) if method == "Describe" else node_block(w, "node")]
        return setup
    return [inputs(i) for i in range(48)]


CASES = []
for code, size in TYPES.items():
    G = "@" + generic(code)
    CASES += [
        {"name": f"?Load{G}UEAAXPEA{O}PEB{N}@Z", "ret": "void", "inputs": member_case(code, size, "Load"), "fakes": FAKES},
        {"name": f"?Save{G}UEAAXPEB{O}PEA{N}@Z", "ret": "void", "inputs": member_case(code, size, "Save"), "fakes": FAKES},
        {"name": f"?LoadState{G}UEAAXPEA{O}PEB{N}@Z", "ret": "void", "inputs": member_case(code, size, "Load"),
         "fakes": FAKES},
        {"name": f"?SaveState{G}UEAAXPEB{O}PEA{N}@Z", "ret": "void", "inputs": member_case(code, size, "Save"),
         "fakes": FAKES},
        {"name": f"?GetUiInfo{G}UEAAXPEB{O}{X}@Z", "ret": "void", "inputs": member_case(code, size, "Describe"),
         "fakes": FAKES},
        {"name": f"?SetValue{G}UEAAXPEB{O}PEBX@Z", "ret": "void", "inputs": member_case(code, size, "Set")},
        {"name": f"?GetValue{G}UEAAXPEB{O}PEAX@Z", "ret": "void", "inputs": member_case(code, size, "Get")},
        {"name": f"?GetValue{G}UEAAPEAXPEB{O}@Z", "ret": "ptr", "inputs": member_case(code, size, "Address")},
        {"name": f"?GetNomadObject{G}UEAAPEA{O}PEBV2@@Z", "ret": "ptr", "inputs": member_case(code, size, "Object")},
        {"name": f"?GetUiWrapper{G}UEAAPEAUUiGenericType@@XZ", "ret": "ptr", "inputs": member_case(code, size, "Ui")},
    ]


# --- registration
def create(seed):
    def setup(w):
        rng.seed(seed)
        active(w, rng.randrange(3), rng.randrange(6))
        combined = rng.randrange(0x4000) << 6 | rng.randrange(64) if seed % 4 else rng.getrandbits(32)
        return [w.cstr(rng.choice(NAMES)), combined, ui_wrapper(w) if seed % 3 else 0]
    return setup


def base(seed):
    def setup(w):
        rng.seed(seed)
        return [w.alloc(b"\xCD" * 0x20), w.cstr(NAMES[seed % len(NAMES)]) if seed else 0, rng.getrandbits(32)]
    return setup


# pairs a name with the type's by-pointer code
CASES += [{"name": f"??$Create@UGenericTypeHandler@@{code}@CMemberFactory@@YAXPEBDPEA{code}PEAUUiGenericType@@@Z",
           "ret": "void", "inputs": [create(i) for i in range(30)]} for code in TYPES]


def push_member(capacity):
    return lambda w: [active(w, 2, capacity) and w.alloc(8)]


def push_members(seed):
    def setup(w):
        rng.seed(seed)
        items = [struct.pack("<Q", w.alloc(8)) for _ in range(seed % 7)]
        active(w, rng.randrange(4), rng.randrange(9))
        return [w.alloc(w.vector(items))]
    return setup


# --- descriptors
def descriptor(seed, xml=False):
    def setup(w):
        rng.seed(seed)
        members = []
        for _ in range(seed % 6):
            code, size = rng.choice(list(TYPES.items())[:9])
            members.append(struct.pack("<Q", basic(w, code, size, rng.randrange(32))[1]))
        d = w.alloc(w.vector(members) + bytes([1]) + bytes(7))
        return [d, w.alloc(rng.randbytes(0x40)), xml_ref(w) if xml else node_block(w, "node")]
    return setup


DESCRIBED = "??_7CNomadDbObject@@6B@"
GET_DESCRIPTOR = "?GetDescriptor@CNomadDbObject@@UEBAAEBVCNomadObjectDescriptor@@XZ"
LEGACY = "?LoadFromXML_Legacy@CNomadObject@@UEAAXAEBVXmlConstNodeRef@@@Z"


def described(argument):
    """An object of which GetDescriptor gives what is at +0x38."""
    def inputs(seed):
        def setup(w):
            d, _, _ = descriptor(seed)(w)
            data = bytearray(rng.randbytes(0x40))
            data[:8] = struct.pack("<Q", w.va(DESCRIBED))
            data[0x38:] = struct.pack("<Q", d)
            if argument == "xml":
                arg = xml_ref(w)
            else:
                arg = node_block(w, "node", xml=xml_block(w.m) if seed % 2 else 0)
            return [w.alloc(data), arg]
        return setup
    return [inputs(i) for i in range(24)]


# LoadFromXML_Legacy is an empty function, folded with every other: only its slot's call is seen. RebuildChildrenList
# and the members' own node functions work on the temporary CTextNode, so there the calls are logged without its address.
def without_node(fakes):
    def wrap(fn):
        def model(r):
            before = len(r.m.calls)
            result = fn(r)
            r.m.calls[before:] = [tuple("stack" if isinstance(v, int) and 0x100000 <= v < 0x200000 else v for v in c)
                                  for c in r.m.calls[before:]]
            return result
        return model
    return {k: wrap(v) for k, v in fakes.items()}


def rebuild(r):
    node = r.arg(0)
    r.m.calls.append(("RebuildChildrenList", r.read(node + 8, 4), r.read(node + 0x20, 8), r.read(node + 0x30, 16)))


def legacy(r):
    r.m.calls.append(("legacy", r.m.u64(r.arg(1)))) if r.arg(0) >= 0x10000000 else None


OBJECT = {**without_node(FAKES), GET_DESCRIPTOR: lambda r: r.m.u64(r.arg(0) + 0x38)}
del OBJECT["?GetLegacyXML@CTextNode@@UEBA?AVXmlConstNodeRef@@XZ"]
XML = {**OBJECT, "?RebuildChildrenList@CTextNode@@AEAAXXZ": rebuild, LEGACY: legacy}
NODE = {**OBJECT, **{k: v for k, v in FAKES.items() if "GetLegacyXML" in k}, LEGACY: legacy}

CASES += [
    {"name": "??0CMemberBase@@QEAA@PEBDK@Z", "ret": "ptr", "inputs": [base(i) for i in range(30)]},
    {"name": f"?PushBackMember{C}SAXPEAVCMemberBase@@@Z", "ret": "void", "inputs": [push_member(n) for n in range(2, 8)]},
    {"name": f"?PushBackMembers{C}SAXAEB{VECTOR}@Z", "ret": "void", "inputs": [push_members(i) for i in range(30)]},
    {"name": f"?SetActiveContainer{C}SAPEA{VECTOR}PEAV2@@Z", "ret": "ptr",
     "inputs": [lambda w: [active(w) and w.alloc(16)], lambda w: [w.alloc(16)], lambda w: [active(w) and 0]]},
    {"name": f"?Load{C}QEBAXPEA{O}PEB{N}@Z", "ret": "void", "inputs": [descriptor(i) for i in range(24)], "fakes": FAKES},
    {"name": f"?Save{C}QEBAXPEB{O}PEA{N}@Z", "ret": "void", "inputs": [descriptor(i) for i in range(24)], "fakes": FAKES},
    {"name": f"?LoadState{C}QEBAXPEA{O}PEB{N}@Z", "ret": "void", "inputs": [descriptor(i) for i in range(24)],
     "fakes": FAKES},
    {"name": f"?SaveState{C}QEBAXPEB{O}PEA{N}@Z", "ret": "void", "inputs": [descriptor(i) for i in range(24)],
     "fakes": FAKES},
    {"name": f"?GetMembersDescription{C}QEBAXPEB{O}{X}@Z", "ret": "void",
     "inputs": [descriptor(i, True) for i in range(24)], "fakes": FAKES},
    {"name": f"?Load@CNomadObject@@QEAAXPEB{N}@Z", "ret": "void", "inputs": described("node"), "fakes": NODE},
    {"name": f"?Save@CNomadObject@@QEBAXPEA{N}@Z", "ret": "void", "inputs": described("node"), "fakes": OBJECT},
    {"name": "?LoadFromXML@CNomadObject@@QEAAXAEBVXmlConstNodeRef@@@Z", "ret": "void", "inputs": described("xml"),
     "fakes": XML},
    {"name": f"?SaveToXML@CNomadObject@@QEBAX{X}@Z", "ret": "void", "inputs": described("xml"), "fakes": XML},
]


# --- CEnumMember
def enum_member(seed):
    def setup(w):
        rng.seed(seed)
        rows = [struct.pack("<QB3xi", w.cstr(rng.choice(NAMES)), rng.randrange(2), rng.randrange(-5, 500))
                for _ in range(seed % 5)]
        remote = 0
        if seed % 3 == 0:
            remote = w.alloc(w.vector([struct.pack("<Qi4x", w.cstr(rng.choice(NAMES)), rng.randrange(-5, 500))
                                       for _ in range(rng.randrange(5))]))
        return member(w, "??_7CEnumMember@@6B@", "enumType", 0,
                      w.vector(rows, len(rows) + rng.randrange(2)), struct.pack("<Q", remote))
    return setup


def enum_ui(seed):
    return lambda w: [enum_member(seed)(w), w.alloc(8), xml_ref(w)]


# The two AddValue have no case: they copy a temporary with its padding, which in the original is what its frame held.
CASES += [
    {"name": "??0CEnumMember@@QEAA@PEBD@Z", "ret": "ptr",
     "inputs": [lambda w, n=n: [w.alloc(b"\xCD" * 0x38), w.cstr(n)] for n in NAMES]},
    {"name": f"?GetUiInfo@CEnumMember@@UEAAXPEB{O}{X}@Z", "ret": "void", "inputs": [enum_ui(i) for i in range(30)],
     "fakes": FAKES},
]


# --- the member templates of membertemplates.cpp
FLOATS = "V?$ndVector@MVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
WHEELED, QUALITY = "VCVehicleWheeledPhysComponent@@", "VCPhysicQualityConfig@@"
OFFSET = f"?$COffsetMember@{QUALITY}$$BY01KUGenericTypeHandler@@$0BD@@@"
HANDLER = f"?$GenericContainerHandler@V?$NomadVectorProvider@{WHEELED}{FLOATS}@@UNoChildTypeHandler@@@@"
CONTAINER = f"?$CContainerMember@{WHEELED}{FLOATS}V{HANDLER}$0BP@$00@@"
FLAGS = {1: "$00", 3: "$02", 15: "$0P@", 19: "$0BD@", 31: "$0BP@"}


def offset_member(kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            m = member(w, f"??_7{OFFSET}6B@", rng.choice(NAMES), 0x13,
                       struct.pack("<iIQ", rng.randrange(0, 0x30, 4), rng.randrange(3), ui_wrapper(w) if seed % 2 else 0))
            return [m, w.alloc(rng.randbytes(0x40)), xml_ref(w) if kind == "Describe" else node_block(w, "node")]
        return setup
    return [inputs(i) for i in range(20)]


def handler_bytes(w):
    element, content = rng.choice(NAMES), rng.choice(NAMES)
    return struct.pack("<QIIQII", w.cstr(element), crc(element), 0, w.cstr(content), crc(content), 0), element


def elements_node(w, element):
    """A node with children, some of them the container's elements."""
    children = [node_block(w, element if rng.random() < 0.7 else "other") for _ in range(rng.randrange(8))]
    return node_block(w, "container", children)


def floats(w):
    count = rng.randrange(6)
    return w.vector([struct.pack("<f", rng.uniform(-9, 9)) for _ in range(count)], count + rng.randrange(4))


def buckets(w):
    """The bucket allocator's sizes, which growing a vector looks at."""
    w.u8(w.va("?s_initialized@MemMngBucketAllocator@@0_NA"), 1)
    w.write(w.va("?BucketSizeListLookUp@MemMngBucketAllocator@@0PAEA"), bytes(min(i // 4, 12) for i in range(64)))


def container_handler(kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            if seed % 2:
                buckets(w)
            data, element = handler_bytes(w)
            handler, parent, vector = w.alloc(data), w.alloc(0x20), w.alloc(floats(w))
            if kind == "Load":
                return [handler, elements_node(w, element) if seed % 9 else 0, parent, vector]
            if kind == "Save":
                return [handler, node_block(w, "container"), parent, vector]
            return [handler, xml_ref(w), parent, vector, w.alloc(16), ui_wrapper(w) if seed % 3 else 0]
        return setup
    return [inputs(i) for i in range(40)]


def count_children(seed):
    def setup(w):
        rng.seed(seed)
        data, element = handler_bytes(w)
        return [w.alloc(data), elements_node(w, element) if seed else 0]
    return setup


def container_member(kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            data, element = handler_bytes(w)
            at = rng.randrange(8, 0x30, 8)
            m = member(w, f"??_7{CONTAINER}6B@", rng.choice(NAMES), 31,
                       struct.pack("<iIQ", at, 0, ui_wrapper(w) if seed % 2 else 0), data)
            parent = bytearray(0x50)
            parent[at:at + 16] = floats(w)
            return [m, w.alloc(parent), xml_ref(w) if kind == "Describe" else node_block(w, "node")]
        return setup
    return [inputs(i) for i in range(20)]


# findChild of a container's name gives a node with elements in it
def find_elements(r):
    child = child_of(r, False)
    if child:
        wanted = r.m.u64(r.arg(1) - 8 + 0x38) & 0xFFFFFFFF  # the member's own handler's m_elementID
        leaves = []
        for i in range(3):
            leaf = r.alloc(0x60)
            r.write(leaf, struct.pack("<QQ", r.m.vas[TEXT_NODE][0], 100) + bytes(0x40) + struct.pack("<QQ", wanted + (i == 1), 0))
            leaves.append(leaf)
        array = r.alloc(24)
        r.write(array, struct.pack("<QQQ", *leaves))
        r.write(child + 0x20, struct.pack("<Q", 3))
        r.write(child + 0x48, struct.pack("<Q", array))
    return child


def group(kind, vtable, flags):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            members = []
            for _ in range(seed % 5):
                code, size = rng.choice(list(TYPES.items())[:9])
                members.append(struct.pack("<Q", basic(w, code, size, rng.randrange(32) & (0xF if seed % 3 == 0 else 31))[1]))
            m = member(w, vtable, rng.choice(NAMES), flags, w.vector(members),
                       struct.pack("<Q", ui_wrapper(w) if seed % 2 else 0), value_type=16)
            tree = 0 if seed % 7 == 3 and kind == "Load" else node_block(w, "node")
            return [m, w.alloc(rng.randbytes(0x40)), xml_ref(w) if kind == "Describe" else tree]
        return setup
    return [inputs(i) for i in range(30)]


def create_group(name):
    return lambda w: [active(w, 1, 2) and w.cstr(name)]


def create_offset(seed):
    def setup(w):
        rng.seed(seed)
        active(w, 1, 1 + seed)
        return [w.cstr(rng.choice(NAMES)), rng.randrange(0x100), rng.randrange(5), ui_wrapper(w)]
    return setup


def create_container(this):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            active(w, 1, 1 + seed)
            names = [w.cstr(rng.choice(NAMES)) for _ in range(4)]
            args = [rng.randrange(0x100), *names, ui_wrapper(w)]
            return [w.alloc(b"\xCD" * 0x50), *args] if this else args
        return setup
    return [inputs(i) for i in range(12)]


TREES = {**FAKES, "?findChild@CTextNode@@UEBAPEBVISerializableNode@@" + KEY + "@Z": find_elements}
METHODS = [("Load", f"UEAAXPEA{O}PEB{N}@Z", "Load"), ("Save", f"UEAAXPEB{O}PEA{N}@Z", "Save"),
           ("LoadState", f"UEAAXPEA{O}PEB{N}@Z", "Load"), ("SaveState", f"UEAAXPEB{O}PEA{N}@Z", "Save"),
           ("GetUiInfo", f"UEAAXPEB{O}{X}@Z", "Describe")]
CASES += [{"name": f"?{m}@{OFFSET}{sig}", "ret": "void", "inputs": offset_member(kind), "fakes": FAKES}
          for m, sig, kind in METHODS]
CASES += [{"name": f"?{m}@{CONTAINER}{sig}", "ret": "void", "inputs": container_member(kind), "fakes": TREES}
          for m, sig, kind in METHODS]
P, V = f"PEA{WHEELED}", f"AEA{FLOATS}"
CASES += [
    {"name": f"?Load@{HANDLER}QEAAXPEB{N}{P}{V}@Z", "ret": "void", "inputs": container_handler("Load"), "fakes": FAKES},
    {"name": f"?LoadState@{HANDLER}QEAAXPEB{N}{P}{V}@Z", "ret": "void", "inputs": container_handler("Load"),
     "fakes": FAKES},
    {"name": f"?Save@{HANDLER}QEAAXPEA{N}{P}{V}@Z", "ret": "void", "inputs": container_handler("Save"), "fakes": FAKES},
    {"name": f"?SaveState@{HANDLER}QEAAXPEA{N}{P}{V}@Z", "ret": "void", "inputs": container_handler("Save"),
     "fakes": FAKES},
    {"name": f"?GetUiInfo@{HANDLER}QEAAX{X}PEB{WHEELED}AEB{FLOATS}{KEY}PEAUUiGenericType@@@Z", "ret": "void",
     "inputs": container_handler("Describe"), "fakes": FAKES},
    {"name": "?GetChildrenCount@GenericContainerHandlerBase@@IEBAKPEBVISerializableNode@@@Z", "ret": "u32",
     "inputs": [count_children(i) for i in range(30)], "fakes": FAKES},
    {"name": f"?GetUiWrapper@{CONTAINER}UEAAPEAUUiGenericType@@XZ", "ret": "ptr", "inputs": container_member("Ui")},
    {"name": f"??0{CONTAINER}QEAA@PEQ{WHEELED[1:]}{FLOATS}PEBD111PEAUUiGenericType@@@Z", "ret": "ptr",
     "inputs": create_container(True)},
    {"name": f"??$Create@{WHEELED}{FLOATS}@?$CContainerMemberFactory@VGenericContainerHandler@@VNomadVectorProvider@@"
             f"UNoChildTypeHandler@@$0BP@$00@@SAXPEQ{WHEELED[1:]}{FLOATS}PEBD111PEAUUiGenericType@@@Z", "ret": "void",
     "inputs": create_container(False)},
    {"name": f"??$Create@{QUALITY}$$BY01K@?$COffsetMemberFactory@UGenericTypeHandler@@$0BD@@@SAXPEBDPEQ{QUALITY[1:]}Y01KK"
             "PEAUUiGenericType@@@Z", "ret": "void", "inputs": [create_offset(i) for i in range(12)]},
]
CASES += [{"name": f"?{m}@?$CGroupMember@$00{code}@@{sig}", "ret": "void",
           "inputs": group(kind, f"??_7?$CGroupMember@$00{code}@@6B@", flags), "fakes": FAKES}
          for flags, code in FLAGS.items() for m, sig, kind in METHODS]
CASES += [{"name": f"?{m}@?$CGroupMember@$0A@$0BP@@@{sig}", "ret": "void",
           "inputs": group(kind, "??_7?$CGroupMember@$00$0BP@@@6B@", 31), "fakes": FAKES} for m, sig, kind in METHODS]
CASES += [{"name": f"?Create@?$CGroupMember@$00{code}@@SAPEAV1@PEBD@Z", "ret": "ptr",
           "inputs": [create_group(n) for n in NAMES]} for code in FLAGS.values()]


# --- entityidpatcher.cpp, uitype.cpp, deduplicatedstructimpl.cpp
IDS = "V?$ndVectorMap@VEntityId@@V1@U?$LessThan@VEntityId@@@@VNoLock@@V?$ndVector@U?$Pair@VEntityId@@V1@@@VNoLock@@" \
      "U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@@"
TABLE = "?ms_idsTable@CEntityIdPatcher@@0PEBV?$ndVectorMap@"


def patcher(count, wanted):
    def setup(w):
        ids = [2**40 * (i // 2) + 5 * i for i in range(count)]  # some differ in the high half alone
        table = w.alloc(w.vector([struct.pack("<QQ", i, i + 1000) for i in ids])) if count >= 0 else 0
        w.u64(w.va(next(n for n in w.m.vas if n.startswith(TABLE))), table)
        return [w.alloc(8), wanted(ids)]
    return setup


def described_type(flags, description, min_max):
    def setup(w):
        this = struct.pack("<QIIQQ", 0, flags, 0, ui_min_max(w) if min_max else 0, w.cstr("text") if description else 0)
        return [w.alloc(this), xml_ref(w)]
    return setup


def ui_min_max(w):
    """An object whose second virtual function is SaveToXml: any vtable will do, the function is replaced."""
    return w.alloc(struct.pack("<Q", w.alloc(struct.pack("<QQ", 0, w.va(MIN_MAX)))))


MIN_MAX = "?GetSingleObject@CNomadDbObject@@QEBA_NXZ"
CASES += [
    {"name": "?SaveDescription@UiBasicType@@UEAAXAEBVXmlNodeRef@@@Z", "ret": "void",
     "inputs": [described_type(f, d, m) for f in (0, 1, 2, 3, 4, 0x102) for d in (0, 1) for m in (0, 1)],
     "fakes": {**XML, MIN_MAX: lambda r: r.m.calls.append(("SaveToXml", r.arg(0), r.m.u64(r.arg(1))))}},
    {"name": "?Add@SDedupObjectHasher@@QEAAXPEBXK@Z", "ret": "void",
     "inputs": [lambda w, n=n: [w.alloc(struct.pack("<Q", 0xCBF29CE484222325 + n)), w.alloc(bytes(range(250, 250 - n, -1))
                                                                                       + b"\1"), n]
                for n in (0, 1, 2, 7, 8, 33)]},
    {"name": "?Patch@CEntityIdPatcher@@SA?AVEntityId@@V2@@Z", "ret": "ptr",
     "inputs": [patcher(n, f) for n in range(-1, 9) for f in (
         lambda ids: 0, lambda ids: 2**62, lambda ids: ids[0] if ids else 3, lambda ids: ids[-1] if ids else 3,
         lambda ids: ids[len(ids) // 2] + 1 if ids else 3, lambda ids: ids[len(ids) // 2] if ids else 3)]},
]
CASES += [{"name": f"?{m}@CEntityIdPatcher@@SAXAEB{IDS}@Z", "ret": "void", "inputs": [[0x1000]]}
          for m in ("AddIdsTable", "RemoveIds")]
