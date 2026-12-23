"""code/engineservices/nomadconfigobject"""
import random
import struct

from harness import ROOT, read_tsv
from nomad_fakes import FAKES, crc, log, member, node_block, ui_wrapper, xml_block, xml_ref, xml_set

rng = random.Random(22)
CONFIGS = ("CNomadConfigObject", "CCrashHandlerConfig", "CBloombergConfig", "CAlternateBloombergServerConfig",
           "CEngineServicesConfig")
HIERARCHY = "PEBUSHierarchyInfo@CDynamicType@@XZ"
O, N, X = "VCNomadObject@@", "VISerializableNode@@", "AEBVXmlNodeRef@@"


def blank(size):
    return lambda w: [w.alloc(b"\xCD" * size)]


CASES = []
for name in CONFIGS:
    descriptor = f"?ms_descriptor@{name}@@1VCNomadObjectDescriptorBSS@@A"

    def done(w, d=descriptor):
        w.write(w.va(d) + 0x10, b"\1")
        return [w.alloc(8)]
    if name == "CEngineServicesConfig":
        # Not compared: CEnumMember::AddValue copies the padding of a pair from the stack, so the original's own bytes
        # there are chance. With the machine's stack filled with zeros both functions match.
        CASES += [{"name": f"?GetClassHierarchyInfo@{name}@@SA{HIERARCHY}", "ret": "ptr", "inputs": [[]]},
                  {"name": f"?GetHierarchyInfo@{name}@@UEBA{HIERARCHY}", "ret": "ptr", "inputs": [[0]]}]
        continue
    CASES += [
        {"name": f"?RegisterProperties@{name}@@SAXXZ", "ret": "void", "inputs": [[], done]},
        {"name": f"?GetDescriptor@{name}@@UEBAAEBVCNomadObjectDescriptor@@XZ", "ret": "ptr", "inputs": [[0], done]},
        {"name": f"?GetClassHierarchyInfo@{name}@@SA{HIERARCHY}", "ret": "ptr", "inputs": [[]]},
        {"name": f"?GetHierarchyInfo@{name}@@UEBA{HIERARCHY}", "ret": "ptr", "inputs": [[0]]},
    ]
CASES += [
    {"name": "??0CNomadConfigObject@@QEAA@XZ", "ret": "ptr", "inputs": [blank(8)]},
    {"name": "??0CCrashHandlerConfig@@QEAA@XZ", "ret": "ptr", "inputs": [blank(0x48)]},
    {"name": "??0CBloombergConfig@@QEAA@XZ", "ret": "ptr", "inputs": [blank(0x58)]},
    {"name": "??0CAlternateBloombergServerConfig@@QEAA@XZ", "ret": "ptr", "inputs": [blank(0x30)]},
    {"name": "?Initialize@CNomadConfigObject@@QEAAXXZ", "ret": "void", "inputs": [[0x1234]],
     "fakes": {"?LoadDefault@CNomadConfigObject@@QEAA_NXZ": lambda r: 1},
     "observe": {"?LoadDefault@CNomadConfigObject@@QEAA_NXZ": 1}},
]


# --- saving by tag
def described(seed):
    """An object with members of which some are kept in the config, some in the profile, some nowhere."""
    def setup(w):
        rng.seed(seed)
        members = []
        for i in range(seed % 7):
            ui = w.alloc(struct.pack("<QI", w.va("??_7UiNomadConfigObject@@6B@"), rng.choice([0, 2, 4, 6])) + bytes(0x1C)) \
                if rng.random() < 0.8 else 0
            members.append(struct.pack("<Q", member(
                w, "??_7?$CGenericMember@KU?$GenericTypeHandler@K@@@@6B@", "member%d" % i, rng.choice([3, 19, 19, 17]),
                struct.pack("<IIQ", 8 + 4 * i, 0, ui))))
        d = w.alloc(w.vector(members) + bytes([1]) + bytes(7))
        this = bytearray(rng.randbytes(0x40))
        this[:8], this[0x38:] = struct.pack("<Q", w.va("??_7CNomadConfigObject@@6B@")), struct.pack("<Q", d)
        tag = rng.choice(["UseInProfile", "UseInConfig", "UseInConsole"])
        w.u64(w.va("?s_currentTag@CNomadConfigObject@@1PEBDEB"), w.cstr("UseInProfile"))
        return [w.alloc(this), node_block(w, "node"), w.cstr(tag)]
    return setup


# The descriptions are kept as Python data: a node's children and attributes, by address.
def tree(r):
    return r.m.__dict__.setdefault("xml_tree", {})


def create_node(r):
    node = xml_block(r.m)
    r.write(node + 8, struct.pack("<I", 0))
    log(r, "CreateXmlNode", r.cstr(0))
    r.m.xml_tree = {node: ([], {})}
    return node


def new_child(r):
    child = xml_block(r.m)
    r.write(child + 8, struct.pack("<I", 1))
    tree(r).setdefault(r.arg(0), ([], {}))[0].append(child)
    tree(r)[child] = ([], {})
    r.write(r.arg(1), struct.pack("<Q", child))
    return r.arg(1)


def get_child(r):
    child = tree(r)[r.arg(0)][0][r.arg(2) & 0xFFFFFFFF]
    r.write(child + 8, struct.pack("<I", struct.unpack("<I", r.read(child + 8, 4))[0] + 1))
    r.write(r.arg(1), struct.pack("<Q", child))
    return r.arg(1)


def get_text(r):
    key = r.cstr(1)
    log(r, "getAttr", key)
    text = tree(r)[r.arg(0)][1].get(key)
    if text is None:
        return 0
    va = r.alloc(len(text) + 1)
    r.write(va, text + b"\0")
    return va


def set_number(r):
    tree(r)[r.arg(0)][1][r.cstr(1)] = b"%d" % struct.unpack("<i", r.read(r.arg(2), 4))[0]


def scan(r):
    assert r.cstr(1) == b"%i"
    r.write(r.arg(2), struct.pack("<i", int(r.cstr(0))))
    return 1


SAVING = {
    **FAKES,
    "?GetDescriptor@CNomadConfigObject@@UEBAAEBVCNomadObjectDescriptor@@XZ": lambda r: r.m.u64(r.arg(0) + 0x38),
    "?CreateXmlNode@@YAPEAVIXmlNode@@PEBD@Z": create_node,
    "?newChild@CXmlNode@@UEAA?AVXmlNodeRef@@PEBD@Z": new_child,
    "?getChild@CXmlNode@@UEAA?AVXmlNodeRef@@H@Z": get_child,
    "?getAttr@CXmlNode@@UEBAPEBDPEBD@Z": get_text,
    "??$setAttr@H@IXmlNode@@QEAAXPEBDAEBH@Z": set_number,
    # the slot of getChildCount() holds a function shared with others
    0x180D91270: lambda r: len(tree(r).get(r.arg(0), ([],))[0]),
}
del SAVING["?SaveDescription@UiNomadConfigObject@@UEAAXAEBVXmlNodeRef@@@Z"]
CASES += [
    {"name": f"?SaveConfig@CNomadConfigObject@@QEBAXPEA{N}PEBD@Z", "ret": "void",
     "inputs": [described(i) for i in range(60)], "fakes": SAVING, "imports": {"sscanf": scan}},
    {"name": f"?Save@CNomadConfigObject@@QEBAXPEA{N}@Z", "ret": "void", "inputs": [described(i) for i in range(12)],
     "fakes": SAVING, "imports": {"sscanf": scan}},
]


def ui_config(seed):
    def setup(w):
        rng.seed(seed)
        return [w.alloc(struct.pack("<QIIQQIB3x", 0, seed if seed < 64 else rng.getrandbits(32), 0, w.cstr("help"),
                                    w.cstr("prefix"), rng.randrange(9), rng.randrange(2))), xml_ref(w)]
    return setup


CASES.append({"name": f"?SaveDescription@UiNomadConfigObject@@UEAAX{X}@Z", "ret": "void",
              "inputs": [ui_config(i) for i in range(70)],
              "fakes": {**{k: v for k, v in FAKES.items() if "UiNomad" not in k},
                        "??$setAttr@H@IXmlNode@@QEAAXPEBDAEBH@Z": xml_set(4),
                        "??$setAttr@K@IXmlNode@@QEAAXPEBDAEBK@Z": xml_set(4)}})


# --- CEngineServicesConfig
def engine_config(w, **at):
    rng.seed(9)
    data = bytearray(rng.randbytes(0x130))
    for offset, value in at.items():
        offset = int(offset[1:], 16)
        data[offset:offset + 4] = struct.pack("<I", value & 0xFFFFFFFF)
    return w.alloc(data)


def out_of_order(wanted, paused, stepped):
    def setup(w):
        timer = bytearray(0x60)
        timer[0x58], timer[0x59] = paused, stepped
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(timer))
        return [engine_config(w, x124=wanted)]
    return setup


def version_file(folder):
    def setup(w):
        w.u64(w.va("?ms_instance@CNomadPath@@1PEAV1@EA"), w.alloc(struct.pack("<QQ", 0, w.string(folder))))
        return [w.alloc(b"\xCD" * 0x130)]
    return setup


def formatted(r):
    log(r, "printf", r.cstr(1), r.cstr(2), r.cstr(3))
    text = r.cstr(2) + b"\\" + r.cstr(3)
    block = r.alloc(0x19 + len(text))
    r.write(block, struct.pack("<QQQ", 1, len(text), len(text) + 1) + text + b"\0")
    r.write(r.arg(0), struct.pack("<Q", block))
    return r.arg(0)


STRING = "V?$ndStringBase@D@@"
VERSION = {f"?printf@ndStringUtils@@YA?B{STRING}PEBDZZ": formatted,
           f"?ParseBuildVersion@CEngineServicesConfig@@AEAAXAEA{STRING}@Z":
           lambda r: log(r, "ParseBuildVersion", r.arg(0), r.read(r.m.u64(r.arg(1)) + 0x18, 12))}
CASES += [
    {"name": "?IsOutOfOrderUpdate@CEngineServicesConfig@@QEBA_NXZ", "ret": "bool",
     "inputs": [out_of_order(a, b, c) for a in (0, 1, 256) for b in (0, 1) for c in (0, 1)]},
    {"name": f"?GetSpecialVersionTypeStr@CEngineServicesConfig@@QEBA?A{STRING}XZ", "ret": "ptr",
     "inputs": [lambda w, v=v: [engine_config(w, x118=v), w.alloc(8)] for v in (0, 1, 2, 3, -1)]},
    {"name": f"?SetSpecialVersionType@CEngineServicesConfig@@QEAAXAEB{STRING}@Z", "ret": "void",
     "inputs": [lambda w, s=s: [engine_config(w), w.alloc(struct.pack("<Q", w.string(s)))]
                for s in (None, "", "main", "MAIN", "closed_beta", "Coop_Trial", "other")]},
    {"name": "?SetResourceLodString@CEngineServicesConfig@@AEAAXPEBD@Z", "ret": "void",
     "inputs": [lambda w, s=s: [engine_config(w), w.cstr(s) if s is not None else 0]
                for s in (None, "", "LOD_SD", "lod_sd", "Lod_Hd", "LOD_ALL", "lod_all", "LOD_", "LOD_ALLS", "other")]},
    {"name": "?ParseEngineBuildVersion@CEngineServicesConfig@@AEAAXXZ", "ret": "void",
     "inputs": [version_file(f) for f in ("c:\\game", "", None)], "fakes": VERSION},
    {"name": "??0CEngineServicesConfig@@IEAA@XZ", "ret": "ptr", "inputs": [version_file("c:\\game")],
     "fakes": {**VERSION, "?LoadDefault@CNomadConfigObject@@QEAA_NXZ": lambda r: log(r, "LoadDefault", r.arg(0))}},
]


# --- nested config objects: CGenericMember over GenericTypeHandler's general form
def nested(name, kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            d = w.alloc(w.vector([struct.pack("<Q", member(
                w, "??_7?$CGenericMember@KU?$GenericTypeHandler@K@@@@6B@", "inner%d" % i, rng.randrange(32),
                struct.pack("<IIQ", 8 + 4 * i, 0, 0))) for i in range(rng.randrange(5))]) + bytes([1]) + bytes(7))
            unnamed = seed % 4 == 0  # an ID that isn't valid: the parent's own node is used
            m = member(w, f"??_7?$CGenericMember@V{name}@@U?$GenericTypeHandler@V{name}@@@@@@6B@", "outer%d" % seed,
                       seed if seed < 32 else 31, struct.pack("<IIQ", 0x10, 0, ui_wrapper(w) if seed % 3 else 0))
            if unnamed:
                w.u32(m + 0x10, 0xFFFFFFFF)
            parent = bytearray(rng.randbytes(0x70))
            parent[0x10:0x18] = struct.pack("<Q", w.va("??_7CNomadConfigObject@@6B@"))
            parent[0x48:0x50] = struct.pack("<Q", d)
            w.u64(w.va("?s_currentTag@CNomadConfigObject@@1PEBDEB"), 0x7000)
            return [m, w.alloc(parent), xml_ref(w) if kind == "xml" else node_block(w, "node")]
        return setup
    return [inputs(i) for i in range(48)]


def direct(cases, name, kind):
    """The handler's own arguments from the member's: (node, member, propertyID[, wrapper])."""
    def turn(setup):
        def inner(w):
            m, parent, node = setup(w)
            args = [node, parent + 0x10, m + 8]
            return args + [w.m.u64(m + 0x28)] if kind == "xml" else args
        return inner
    return [turn(c) for c in cases]


NESTED = {**FAKES, "?GetDescriptor@CNomadConfigObject@@UEBAAEBVCNomadObjectDescriptor@@XZ":
          lambda r: r.m.u64(r.arg(0) + 0x38),
          f"?SaveConfig@CNomadConfigObject@@QEBAXPEA{N}PEBD@Z":
          lambda r: log(r, "SaveConfig", r.arg(0), r.arg(1), r.arg(2))}
for name in ("CCrashHandlerConfig", "CBloombergConfig"):
    M = f"@?$CGenericMember@V{name}@@U?$GenericTypeHandler@V{name}@@@@@@UEAA"
    H = f"@?$GenericTypeHandler@V{name}@@@@SA"
    for method, signature, kind in (("Load", f"XPEA{O}PEB{N}@Z", "node"), ("Save", f"XPEB{O}PEA{N}@Z", "node"),
                                    ("LoadState", f"XPEA{O}PEB{N}@Z", "node"), ("SaveState", f"XPEB{O}PEA{N}@Z", "node"),
                                    ("GetUiInfo", f"XPEB{O}{X}@Z", "xml")):
        CASES.append({"name": f"?{method}{M}{signature}", "ret": "void", "inputs": nested(name, kind), "fakes": NESTED})
    KEY = "AEBVCSerializationID@@"
    CASES += [
        {"name": f"?GetUiInfo{H}X{X}AEBV{name}@@{KEY}PEAUUiGenericType@@@Z", "ret": "void",
         "inputs": direct(nested(name, "xml"), name, "xml"), "fakes": NESTED},
        {"name": f"?GetNomadObject{M}PEA{O}PEBV2@@Z", "ret": "ptr",
         "inputs": [lambda w, c=c: c(w)[:2] for c in nested(name, "node")[:8]]},
    ]


# --- the vector of alternate servers, and the engine config's own member types
SERVER, BLOOM = "VCAlternateBloombergServerConfig@@", "VCBloombergConfig@@"
SERVERS = f"V?$ndVector@{SERVER}VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
HANDLER = f"?$GenericContainerHandler@V?$NomadVectorProvider@{BLOOM}{SERVERS}@@UNoChildTypeHandler@@@@"
FULL = {r["name"] for r in read_tsv(ROOT / "analysis/pc_proto/map/publics.tsv")
        if "AlternateBloombergServerConfig" in r["name"]}


def full(start):
    """The one public name that begins so."""
    found = [n for n in FULL if n.startswith(start)]
    assert len(found) == 1, (start, found)
    return found[0]


CONTAINER = full("?Load@?$CContainerMember@VCBloombergConfig@@")[len("?Load@"):].split("UEAAX")[0]


def servers(w, count, spare=0):
    row = lambda: struct.pack("<QQQIIQQ", w.va("??_7CAlternateBloombergServerConfig@@6B@"), w.string("name"), 0,  # noqa: E731
                              rng.randrange(9999), 0, 0, 0)[:0x30]
    return w.vector([row() for _ in range(count)], count + spare)


def server_members(w):
    """What the class describes itself with: numbers alone, at offsets within it."""
    members = [struct.pack("<Q", member(w, "??_7?$CGenericMember@KU?$GenericTypeHandler@K@@@@6B@", "m%d" % i, 31,
                                        struct.pack("<IIQ", 0x18, 0, 0))) for i in range(rng.randrange(3))]
    w.write(w.va("?ms_descriptor@CAlternateBloombergServerConfig@@1VCNomadObjectDescriptorBSS@@A"),
            w.vector(members) + b"\1")


def handled(kind, through_member):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            server_members(w)
            element = rng.choice(["Server", "Alternate"])
            handler = struct.pack("<QIIQII", w.cstr(element), crc(element), 0, w.cstr("Value"), crc("Value"), 0)
            children = [node_block(w, element if rng.random() < 0.7 else "other", xml=xml_block(w.m) if i % 2 else 0)
                        for i in range(rng.randrange(7))]
            node = xml_ref(w) if kind == "xml" else node_block(w, "servers", children)
            ui = ui_wrapper(w) if seed % 2 else 0
            parent = w.alloc(bytes(0x10) + servers(w, rng.randrange(4), rng.randrange(3)) + bytes(0x38))
            if through_member:
                name = rng.choice(["servers", "x", "AlternateServerConfig", "list"])
                m = member(w, full(f"??_7{CONTAINER}6B@"), name, 3, struct.pack("<iIQ", 0x10, 0, ui), handler)
                return [m, parent, node]
            args = [w.alloc(handler), node, parent, parent + 0x10]
            return args + [w.alloc(struct.pack("<QII", w.cstr("id"), crc("id"), 0)), ui] if kind == "xml" else args
        return setup
    return [inputs(i) for i in range(40)]


def config_member(vtable, rest):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            ui = ui_wrapper(w) if seed % 2 else 0
            m = member(w, vtable, "m%d" % seed, seed if seed < 32 else 3, rest(w, ui))
            return [m, w.alloc(rng.randbytes(0x40)), xml_ref(w) if seed < 0 else node_block(w, "node")]
        return setup
    return inputs


def swap_node(setup):
    def inner(w):
        return [*setup(w)[:2], xml_ref(w)]
    return inner


def called(name):
    return lambda r: log(r, name, r.arg(0), r.arg(1) and r.cstr(1))


ENUM = "?$CGenericMember@KU?$BasicTypeHandlerEnum@K@@@@"
VIRTUAL = "?$CVirtualMember@VCEngineServicesConfig@@PEBDU?$GenericTypeHandler@PEBD@@$00@@"
SET_LOD = "?SetResourceLodString@CEngineServicesConfig@@AEAAXPEBD@Z"
enum = config_member(f"??_7{ENUM}6B@", lambda w, ui: struct.pack("<IIQ", 0x10, 0, ui))
virtual = config_member(f"??_7{VIRTUAL}6B@", lambda w, ui: struct.pack(
    "<QQQ", ui, w.va(SET_LOD), w.va("?GetSingleObject@CNomadDbObject@@QEBA_NXZ")))
for method, signature in (("Load", f"UEAAXPEA{O}PEB{N}@Z"), ("Save", f"UEAAXPEB{O}PEA{N}@Z"),
                          ("LoadState", f"UEAAXPEA{O}PEB{N}@Z"), ("SaveState", f"UEAAXPEB{O}PEA{N}@Z"),
                          ("GetUiInfo", f"UEAAXPEB{O}{X}@Z")):
    kind = "xml" if method == "GetUiInfo" else "node"
    inputs = [enum(i) for i in range(40)]
    CASES.append({"name": f"?{method}@{ENUM}{signature}", "ret": "void", "fakes": FAKES,
                  "inputs": [swap_node(i) for i in inputs] if kind == "xml" else inputs})
    if method in ("Load", "GetUiInfo"):
        CASES.append({"name": full(f"?{method}@{HANDLER[:60]}"), "ret": "void", "inputs": handled(kind, False),
                      "fakes": FAKES})
    if method in ("Load", "Save", "GetUiInfo"):
        CASES.append({"name": full(f"?{method}@?$CContainerMember@{BLOOM}"), "ret": "void",
                      "inputs": handled(kind, True), "fakes": FAKES})
CASES.append({"name": f"?Load@{VIRTUAL}UEAAXPEA{O}PEB{N}@Z", "ret": "void", "inputs": [virtual(i) for i in range(40)],
              "fakes": FAKES})
