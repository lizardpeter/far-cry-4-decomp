"""code/core/xml: ixml.cpp, readonlyxml.cpp, readonlyxml.h, base64.cpp"""
import base64
import struct

from serialization_common import FILE, HEAP, MANAGED, REAL, crc, file_manager, ndfile, packed, rng_for

N, NODE, CONST = "@CReadOnlyXmlNode@@", "VXmlNodeRef@@", "VXmlConstNodeRef@@"
VTABLE = "??_7CReadOnlyXmlNode@@6B@"
ADD = f"?AddReadOnlyString{N}SAJPEBD@Z"
NAMES = ["Entity", "Name", "pos", "Pos", "", "value", "A", "x" * 300]


def document(rng, depth=3, big=False):
    """(version, tree, dictionary); a node is (tag, content, [(name, value)], [children]) of dictionary offsets."""
    strings = {}
    words = NAMES + [f"v{i}" for i in range(80 if big else 9)]

    def text(s):
        if s not in strings:
            strings[s] = sum(len(k) + 1 for k in strings)
        return strings[s]

    def node(depth):
        attributes = [(text(rng.choice(words)), text(rng.choice(words))) for _ in range(rng.randrange(5))]
        tag, content = text(rng.choice(words)), text(rng.choice(words))
        return tag, content, attributes, [node(depth - 1) for _ in range(rng.randrange(4))] if depth else []
    tree = node(depth)
    if big:
        tree = (*tree[:2], tree[2] * 100, [node(0) for _ in range(300)])
    return rng.randrange(3), tree, b"".join(k.encode() + b"\0" for k in strings)


def totals(node):
    below = [totals(c) for c in node[3]]
    return 1 + sum(b[0] for b in below), len(node[2]) + sum(b[1] for b in below)


def nodes_of(node):
    out = packed(node[0]) + packed(node[1]) + packed(len(node[2])) + packed(len(node[3]))
    out += b"".join(b"\0" + packed(k) + packed(v) for k, v in node[2])
    return out + b"".join(map(nodes_of, node[3]))


def binary(doc):
    """The document as a binary XML file (docs/serialization.md)."""
    version, tree, strings = doc
    nodes, attributes = totals(tree)
    return bytes([0, version]) + packed(len(strings)) + packed(nodes) + packed(attributes) + nodes_of(tree) + strings


def in_memory(w, doc, references=1):
    """The document as LoadNodesFromBuffer leaves it; returns the root."""
    version, tree, strings = doc
    nodes, attributes = totals(tree)
    size = 0x20 + 0x38 * nodes + 8 * attributes
    xml = w.alloc(size + len(strings))
    w.write(xml, struct.pack("<QB3xIIIi", xml + size, version, len(strings), nodes, attributes, references))
    w.write(xml + size, strings)
    top = xml + 0x58

    def fill(at, node):
        nonlocal top
        tag, content, attributes, children = node
        values, top = top, top + 8 * len(attributes)
        w.write(values, b"".join(struct.pack("<II", k << 8, v) for k, v in attributes))
        below, top = top, top + 0x38 * len(children)
        w.write(at, struct.pack("<QQQQQIIQ", w.va(VTABLE), len(children), below if children else 0, len(attributes),
                                values if attributes else 0, content, tag, xml))
        for i, c in enumerate(children):
            fill(below + 0x38 * i, c)
    fill(xml + 0x20, tree)
    return xml + 0x20


DOCUMENTS = [document(rng_for(i)) for i in range(30)] + [document(rng_for(99), 1, True)]


def on(*arguments, docs=DOCUMENTS, references=2):
    """`this`, then each argument: a value or make(w, root, rng)."""
    def setup(i, doc):
        def build(w):
            rng = rng_for(i)
            root = in_memory(w, doc, references)
            return [root, *(a(w, root, rng) if callable(a) else a for a in arguments)]
        return build
    return [setup(i, d) for i, d in enumerate(docs)]


def name(w, root, rng):
    return w.cstr(rng.choice([*NAMES, "missing"]).swapcase())


def room(w, root, rng):
    return w.alloc(8)


def reference(w, root, rng):
    """An XmlNodeRef passed by value: to another document, or null."""
    return w.alloc(struct.pack("<Q", in_memory(w, DOCUMENTS[3], rng.randrange(1, 4)) if rng.random() < 0.8 else 0))


def file(w, root, rng):
    return ndfile(w)


def bare(*arguments):
    """A node without a document."""
    def setup(w):
        node = w.alloc(struct.pack("<QQQQQIIQ", w.va(VTABLE), 0, 0, 0, 0, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        return [node, *(a(w, node, rng_for(1)) if callable(a) else a for a in arguments)]
    return setup


def untagged(w):
    """A node with children and no tag of its own."""
    root = in_memory(w, DOCUMENTS[30])
    w.u32(root + 0x2C, 0xFFFFFFFF)
    return [root, w.cstr("Pos")]


def many(value):
    """An attribute index, up to one past the last."""
    return lambda w, root, rng: rng.randrange(struct.unpack("<I", w.read(root + 0x18, 4))[0] + value)


def some_child(w, root, rng):
    return rng.randrange(struct.unpack("<I", w.read(root + 8, 4))[0] or 1)


def attributes(n, filled):
    """A node being built: n attributes, the first `filled` of them set."""
    def setup(w):
        rng = rng_for(n * 10 + filled)
        slots = [struct.pack("<iI", (crc(NAMES[i]) & 0x3FFFFF) << 8 | 5, i) for i in range(filled)]
        slots += [struct.pack("<iI", -256, 0xFFFFFFFF)] * (n - filled)
        node = w.alloc(struct.pack("<QQQQQIIQ", w.va(VTABLE), 0, 0, n, w.alloc(b"".join(slots)), 0, 0, 0))
        return [node, w.cstr(rng.choice(NAMES[:5])), w.cstr("value")]
    return setup


def buffer(w, doc):
    text = w.alloc(nodes_of(doc[1]))
    return [w.alloc(struct.pack("<Q", text)), w.alloc(struct.pack("<Q", w.alloc(0x8000))), 0x1234]


def named(exists=True, xml=True):
    def setup(w):
        file_manager(w, ndfile(w) if exists else 0)
        return [in_memory(w, DOCUMENTS[2]) if xml else bare()(w)[0], w.cstr("a.xml")]
    return setup


def case(what, ret, inputs, fakes=None):
    return {"name": what, "ret": ret, "inputs": inputs, "fakes": {**HEAP, **FILE, **(fakes or {})}, "real": REAL}


STRINGS = {ADD: lambda r: crc(r.cstr(0)) & 0x3FFFFF}


def two(*values):
    """A reference to assign to and what is assigned: `values` tells which of them are null."""
    def setup(w):
        nodes = [in_memory(w, DOCUMENTS[i], i) if v else 0 for i, v in enumerate(values, 1)]
        return [w.alloc(struct.pack("<Q", nodes[0])), nodes[1]]
    return setup


def two_references(*values):
    def setup(w):
        to, node = two(*values)(w)
        return [to, w.alloc(struct.pack("<Q", node))]
    return setup


PAIRS = [(a, b) for a in (0, 1) for b in (0, 1)]
REFERENCES = []
for ref, node, sources in (("XmlNodeRef", "PEAVIXmlNode@@", [""]), ("XmlConstNodeRef", "PEBVIXmlNode@@", ["", NODE])):
    for source in sources:
        other = f"AEB{source}" if source else "AEBV0@"
        REFERENCES += [
            case(f"??0{ref}@@QEAA@{other}@Z", "ptr", [two_references(*p) for p in PAIRS]),
            case(f"??4{ref}@@QEAAAEAV0@{other}@Z", "ptr", [two_references(*p) for p in PAIRS])]
    REFERENCES += [case(f"??0{ref}@@QEAA@{node}@Z", "ptr", [two(*p) for p in PAIRS]),
                   case(f"??4{ref}@@QEAAAEAV0@{node}@Z", "ptr", [two(*p) for p in PAIRS]),
                   case(f"??1{ref}@@QEAA@XZ", "void", [lambda w, p=p: two(*p)(w)[:1] for p in PAIRS])]

rng = rng_for(7)
BYTES = [bytes(range(n)) for n in range(8)] + [rng.randbytes(n) for n in (30, 31, 32, 255, 256)]
CODED = [base64.b64encode(b) for b in BYTES] + [b"QUJD=RUZH", b"QQ", b"QUI", b"Q", b"QU JD\nRUZH", b"-_{}~", b"="]

CASES = REFERENCES + [
    case(f"?LoadNodesFromBuffer{N}SAPEAV1@PEBCK@Z", "ptr",
         [lambda w, d=d: [w.alloc(binary(d)), 0] for d in DOCUMENTS]
         + [lambda w: [w.alloc(b"\0\0\5\0\0" + b"abcde"), 10]]),
    case(f"?LoadFromBuffer{N}QEAAXAEAPEBCAEAPEACPEAVCReadOnlyXml@@@Z", "void",
         [lambda w, d=d: [bare()(w)[0], *buffer(w, d)] for d in DOCUMENTS]),
    case(f"?SizeOf{N}UEBAKXZ", "u32", on() + [bare()]),
    case(f"?AddRef{N}UEBAXXZ", "void", on() + [bare()]),
    case(f"?Release{N}UEBAXXZ", "void", on() + on(references=1) + on(references=0)[:3] + [bare()]),
    case(f"?getTag{N}UEBAPEBDXZ", "ptr", on()),
    case(f"?isTag{N}UEBA_NPEBD@Z", "bool", on(name)),
    case(f"?getContent{N}UEBAPEBDXZ", "ptr", on()),
    case(f"?setTag{N}UEAAXPEBD@Z", "void", on(name)[:9], STRINGS),
    case(f"?setContent{N}UEAAXPEBD@Z", "void", on(name)[:9], STRINGS),
    case(f"?transferContent{N}UEAAXAEAV?$ndStringBase@D@@@Z", "void", on(
        lambda w, root, rng: w.alloc(struct.pack("<Q", w.string(rng.choice((None, "text"))))))[:9], STRINGS),
    case(f"?setAttrInternal{N}AEAAXPEBD0@Z", "void",
         [attributes(n, k) for n in range(6) for k in range(n + 1) if n], STRINGS),
    case(f"?findAttr{N}AEBAJPEBD@Z", "u32", on(name)),
    case(f"?haveAttr{N}EEBA_NPEBD@Z", "bool", on(name)),
    case(f"?getAttr{N}EEBAPEBDPEBD@Z", "ptr", on(name)),
    case(f"?getAttr{N}EEBAPEBDH@Z", "ptr", on(many(1)) + on(-1)[:2]),
    case(f"?getAttrTag{N}EEBAPEBDH@Z", "ptr", on(many(2)) + on(-1)[:2]),
    case(f"?getAttrCount{N}EEBAHXZ", "u32", on()),
    case(f"?getChildCount{N}EEBAHXZ", "u32", on()),
    case(f"?getChildCount{N}EEBAHPEBD@Z", "u32", on(name) + [bare(name), untagged]),
    case(f"?getChild{N}EEAA?A{NODE}H@Z", "ptr", on(room, some_child)),
    case(f"?getChild{N}EEBA?A{CONST}H@Z", "ptr", on(room, some_child)),
    case(f"?saveNodeToFile{N}QEBAXPEAVIFile@@@Z", "void", on(file)),
    case(f"?saveToFile{N}UEBA_NPEAVIFile@@@Z", "bool", on(file)),
    case(f"?saveToFile{N}UEBA_NPEBD@Z", "bool", [named(), named(False), named(True, False)], MANAGED),
    case(f"?copyAttributes{N}EEAAX{CONST}@Z", "void", on(reference)[:9]),
    case(f"?addChild{N}EEAAX{NODE}@Z", "void", on(reference)[:9]),
    case(f"?removeChild{N}EEAAX{NODE}@Z", "void", on(reference)[:9]),
    case(f"?replaceChild{N}EEAAXH{NODE}@Z", "void", on(0, reference)[:9]),
    *(case(f"?{f}{N}EEAAX{p}@Z" if p != "X" else f"?{f}{N}EEAAXXZ", "void", on(0, 0)[:2])
      for f, p in (("removeAllChildren", "X"), ("swapChilds", "HH"), ("ReserveAttr", "H"), ("setAttrText", "PEBD0"),
                   ("removeAttr", "PEBD"), ("removeAllAttributes", "X"))),
    case("?GetEncodedBuffSize@XmlBase64@@YAKK@Z", "u32", [[n] for n in (*range(12), 1000, 0x3FFFFFFF, 0xFFFFFFFF)]),
    case("?EncodeBuff@XmlBase64@@YAXPEBEAEAPEAEK@Z", "void",
         [lambda w, b=b: [w.alloc(b), w.alloc(8), len(b)] for b in BYTES]),
    case("?DecodeBuff@XmlBase64@@YAKPEBEAEAPEAE@Z", "u32",
         [lambda w, t=t: [w.alloc(t + b"\0"), w.alloc(8)] for t in CODED]),
]
