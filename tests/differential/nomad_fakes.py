"""Stand-ins for the trees nomad objects are loaded from and saved to, shared by the test_engineservices_* files.

A node is a block whose vtable is the original's CTextNode one, an XML node one with CXmlNode's; the functions behind
the slots used are replaced, for both sides alike, by models that log the call with what its arguments hold and answer
from the node's name alone. Layout of a node here: +0x20 child count (where getChildCount reads it), +0x48 child
array, +0x50 its name's ID, +0x58 the XML node GetLegacyXML gives.
"""
import struct
import zlib

TEXT_NODE, XML_NODE = "??_7CTextNode@@6B@", "??_7CXmlNode@@6B@"
ACTIVE_CONTAINER = 0x711018  # g_activeContainer, in the emulator's thread-local block
KEY = "AEBVCSerializationID@@"
# type code: (size, how setAttr takes it, the type's code by value or reference in getAttr and setAttr)
SCALARS = {"_N": 1, "E": 1, "F": 2, "G": 2, "H": 4, "J": 4, "K": 4, "_K": 8, "M": 4}
OBJECTS = {"VCStringID@@": 4, "V?$ndVec_tpl@M$02@@": 12, "V?$ndStringBase@D@@": 8}


def crc(s):
    return zlib.crc32(s if isinstance(s, bytes) else s.encode())


def key(r, i):
    """What a CSerializationID argument holds."""
    p = r.arg(i)
    text, value = struct.unpack("<QI", r.read(p, 12))
    return (r.m.cstr(text) if text else None), value


def ndstring(r, p):
    block = struct.unpack("<Q", r.read(p, 8))[0]
    return r.m.cstr(block + 0x18) if block else None


def log(r, *what):
    r.m.calls.append(what)


def get_attr(code, size):
    def model(r):
        name = key(r, 1)
        log(r, "getAttr", code, r.arg(0), *name)
        if name[1] % 5 == 0:
            return 0
        seed = name[1] + (r.m.u64(r.arg(0) + 0x50) if r.arg(0) >= 0x10000000 else 0)  # a node on the stack has no name
        if code == "V?$ndStringBase@D@@":
            text = b"value %d" % seed
            block = r.alloc(0x18 + len(text) + 1)
            r.write(block, struct.pack("<QQQ", 1, len(text), len(text) + 1) + text + b"\0")
            r.write(r.arg(2), struct.pack("<Q", block))
        elif code == "PEBD":
            text = r.alloc(16)
            r.write(text, b"text %d\0" % (seed % 1000))
            r.write(r.arg(2), struct.pack("<Q", text))
        elif code == "_N":
            r.write(r.arg(2), bytes([seed >> 3 & 1]))
        else:
            r.write(r.arg(2), struct.pack("<QQ", seed * 0x9E3779B97F4A7C15 & 2**64 - 1, seed)[:size])
        return 1
    return model


def set_attr(code, size, by_reference):
    def model(r):
        if code == "V?$ndStringBase@D@@":
            value = ndstring(r, r.arg(2))
        elif code == "PEBD":
            value = r.arg(2) and r.cstr(2)
        elif by_reference:
            value = r.read(r.arg(2), size)
        elif code == "M":
            value = struct.pack("<f", r.f32(2))
        else:
            value = r.arg(2) & (1 << 8 * size) - 1
        log(r, "setAttr", code, r.arg(0), *key(r, 1), value)
    return model


def node_block(r_or_w, name, children=(), xml=0):
    """A node: `r_or_w` is a World or, inside a model, the Regs."""
    m = r_or_w.m
    array = m.alloc(8 * len(children)) if children else 0
    if children:
        m.write(array, b"".join(struct.pack("<Q", c) for c in children))
    va = m.alloc(0x60)
    m.write(va, struct.pack("<QQQQQ", m.vas[TEXT_NODE][0], 100, 0, 0, len(children)) + bytes(0x18)
            + struct.pack("<QQQQ", 0, array, crc(name) if name is not None else 0, xml))
    return va


def xml_block(m):
    va = m.alloc(0x60)
    m.write(va, struct.pack("<QQ", m.vas[XML_NODE][0], 1))
    return va


def child_of(r, new):
    """findChild gives a new empty node, or null for every third name; newChild always gives one."""
    name = key(r, 1)
    log(r, "newChild" if new else "findChild", r.arg(0), *name)
    if not new and name[1] % 3 == 0:
        return 0
    child = r.alloc(0x60)
    r.write(child, struct.pack("<QQ", r.m.vas[TEXT_NODE][0], 100) + bytes(0x30) + struct.pack("<QQQQ", 0, 0, name[1], 0))
    return child


def legacy_xml(r):
    out = r.arg(1)
    p = r.m.u64(r.arg(0) + 0x58)
    log(r, "GetLegacyXML", r.arg(0))
    if p:
        n = struct.unpack("<I", r.read(p + 8, 4))[0]
        r.write(p + 8, struct.pack("<I", n + 1))
    r.write(out, struct.pack("<Q", p))
    return out


def get_child(r):
    i = r.arg(1) & 0xFFFFFFFF
    log(r, "getChild", r.arg(0), i)
    return r.m.u64(r.m.u64(r.arg(0) + 0x48) + 8 * i)


def is_tag(r):
    return int(key(r, 1)[1] == r.m.u64(r.arg(0) + 0x50))


def xml_count(step):
    """AddRef and Release, which here never frees."""
    def model(r):
        p = r.arg(0) + 8
        n = struct.unpack("<I", r.read(p, 4))[0] + step
        r.write(p, struct.pack("<I", n))
        log(r, "xml references", r.arg(0), n)
    return model


def xml_new_child(r):
    child = xml_block(r.m)
    log(r, "xml newChild", r.arg(0), r.cstr(2))
    r.write(r.arg(1), struct.pack("<Q", child))
    return r.arg(1)


def xml_set_text(r):
    log(r, "xml setAttr", r.arg(0), r.cstr(1), r.arg(2) and r.cstr(2))


def xml_set(size):
    return lambda r: log(r, "xml setAttr", size, r.arg(0), r.cstr(1), r.read(r.arg(2), size))


def ui_describe(r):
    log(r, "SaveDescription", r.arg(0), r.m.u64(r.arg(1)))


UI_DESCRIBE = "?SaveDescription@UiNomadConfigObject@@UEAAXAEBVXmlNodeRef@@@Z"
UI_WRAPPER = "??_7UiNomadConfigObject@@6B@"
FAKES = {
    "?findChild@CTextNode@@UEBAPEBVISerializableNode@@" + KEY + "@Z": lambda r: child_of(r, False),
    "?newChild@CTextNode@@UEAAPEAV1@" + KEY + "@Z": lambda r: child_of(r, True),
    "?GetLegacyXML@CTextNode@@UEBA?AVXmlConstNodeRef@@XZ": legacy_xml,
    "?isTag@CTextNode@@UEBA_N" + KEY + "@Z": is_tag,
    "?getChild@CTextNode@@UEBAPEBVISerializableNode@@K@Z": get_child,
    "?AddRef@CXmlNode@@UEBAXXZ": xml_count(1),
    "?Release@CXmlNode@@UEBAXXZ": xml_count(-1),
    "?newChild@CXmlNode@@UEAA?AVXmlNodeRef@@PEBD@Z": xml_new_child,
    "?setAttrText@CXmlNode@@UEAAXPEBD0@Z": xml_set_text,
    "??$setAttr@J@IXmlNode@@QEAAXPEBDAEBJ@Z": xml_set(4),
    "??$setAttr@_N@IXmlNode@@QEAAXPEBDAEB_N@Z": xml_set(1),
    UI_DESCRIBE: ui_describe,
    "?getAttr@CTextNode@@UEBA_N" + KEY + "AEAPEBD@Z": get_attr("PEBD", 8),
    "?setAttr@CTextNode@@UEAAX" + KEY + "PEBD@Z": set_attr("PEBD", 8, False),
}
for _code, _size in SCALARS.items():
    FAKES[f"?getAttr@CTextNode@@UEBA_N{KEY}AEA{_code}@Z"] = get_attr(_code, _size)
    FAKES[f"?setAttr@CTextNode@@UEAAX{KEY}{_code}@Z"] = set_attr(_code, _size, False)
for _code, _size in OBJECTS.items():
    FAKES[f"?getAttr@CTextNode@@UEBA_N{KEY}AEA{_code}@Z"] = get_attr(_code, _size)
    FAKES[f"?setAttr@CTextNode@@UEAAX{KEY}AEB{_code}@Z"] = set_attr(_code, _size, True)


def member(w, vtable, name, flags, *rest, value_type=0):
    """A CMemberBase of the class `vtable` is of, with `rest` as the bytes after it."""
    text = w.cstr(name)
    return w.alloc(struct.pack("<QQIIBB6x", w.va(vtable), text, crc(name), 0, flags, value_type) + b"".join(rest))


def ui_wrapper(w):
    return w.alloc(struct.pack("<Q", w.va(UI_WRAPPER)) + bytes(0x20))


def xml_ref(w):
    """An XmlNodeRef."""
    return w.alloc(struct.pack("<Q", xml_block(w.m)))


def active(w, count=0, capacity=0, rng=None):
    """An empty or part filled member list, made this thread's active one."""
    items = [struct.pack("<Q", w.alloc(8)) for _ in range(count)]
    vector = w.alloc(w.vector(items, max(capacity, count)))
    w.u64(ACTIVE_CONTAINER, vector)
    return vector
