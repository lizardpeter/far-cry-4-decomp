"""code/core/xml: xml.cpp, xmlparser.cpp and what readonlyxml.cpp makes CXmlNodes with. The shared strings are a stand-in: a copy for
each, so that who owns which shows."""
import random
import struct

from filefixtures import CRT_HEAP, FILLED, LOCKS, buffer_file, file_manager, log, vtable
from test_core_xml import DOCUMENTS, in_memory, binary

rng = random.Random(77)
CASES = []
N, NODE, CONST, STR = "@CXmlNode@@", "VXmlNodeRef@@", "VXmlConstNodeRef@@", "V?$ndStringBase@D@@"


def insert(r):
    s = r.arg(1)
    if not s:
        copy = 0
    else:
        text = r.cstr(1)
        copy = r.alloc(len(text) + 1)
        r.write(copy, text + b"\0")
        log(r, "Insert", text)
    r.write(r.arg(0), struct.pack("<Q", copy))


def remove(r):
    s = r.m.u64(r.arg(0))
    log(r, "Remove", r.m.cstr(s) if s else None)
    r.write(r.arg(0), bytes(8))


def new_array(r):
    log(r, "new[]", r.arg(0))
    return r.alloc(r.arg(0))


HEAP = {"?Insert@XmlString@@AEAAXPEBD@Z": insert, "?Remove@XmlString@@AEAAXXZ": remove,
        "??_U@YAPEAX_K@Z": new_array, "??_V@YAXPEAX@Z": lambda r: r.m.free(r.arg(0))}


def realloc(r):
    old, new = r.arg(0), r.alloc(r.arg(1))
    if old:
        r.write(new, r.read(old, min(r.m.sizes[old], r.arg(1))))
        r.m.free(old)
    return new


def printed(r):
    log(r, r.cstr(1), r.cstr(2) if r.arg(2) else None, r.arg(3) & 0xFFFFFFFF)
    r.write(r.arg(0), b"an error\0")
    return 8


IMPORTS = {**CRT_HEAP, "realloc": realloc, "sprintf": printed}


def case(name, ret, inputs, **more):
    more["fakes"] = {**HEAP, **more.get("fakes", {})}
    more.setdefault("observe", LOCKS)
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS, **more})


def make(w, tree, references=1, room=0):
    """A CXmlNode and what is below it. tree: (tag, content, [(key, value)], [trees])."""
    tag, content, attributes, children = tree
    kids = [struct.pack("<Q", make(w, c)) for c in children]
    pairs = [struct.pack("<QQ", w.cstr(k), w.cstr(v) if v is not None else 0) for k, v in attributes]
    data = (w.vector(kids, len(kids) + room) if kids or room else bytes(16)) + (w.vector(pairs, len(pairs) + room) if pairs or room else bytes(16))
    return w.alloc(struct.pack("<Q", vtable(w, "CXmlNode")) + data
                   + struct.pack("<QQiI", w.string(content), w.cstr(tag), references, 0))


LEAF = ("leaf", None, [], [])
KEYS = [b"Name", b"name", b"POS", b"x", b"missing", b""]
TREES = [LEAF, ("Entity", "text & <more>", [("Name", "a \"b\" 'c'"), ("pos", ""), ("X", None)], []),
         ("root", None, [("Pos", "1,2")], [LEAF, ("A", "", [("k", "v")], [("B", "deep", [], [LEAF, ("c", None, [], [])]), LEAF]), ("a", "second", [], [LEAF])]),
         ("x" * 600, "\xff\xa0" + "y" * 700, [("k" * 90, "&" * 200)] * 9, [LEAF] * 3), ("t", "", [], [("u", "z", [], [])] * 20)]
TREES += [("e", "q" * n, [("k" * (n // 3), "v" * (n % 7))], [LEAF] * (n % 2)) for n in (490, 495, 500, 501, 502, 503, 505, 507, 508, 509, 510, 511, 512)]


def on(name, ret, *arguments, trees=TREES, references=(2,), room=(0,), **more):
    combos = [()]
    for a in arguments:
        combos = [c + (v,) for c in combos for v in (a if isinstance(a, list) else [a])]
    case(name, ret, [(lambda w, t=t, c=c, n=n, r=r: [make(w, t, n, r), *(v(w) if callable(v) else w.cstr(v) if isinstance(v, bytes) else v
                                                                          for v in c)]) for t in trees for c in combos for n in references for r in room], **more)


ROOM = lambda w: w.alloc(b"\xCD" * 8)  # noqa: E731
OTHER = lambda w: w.alloc(struct.pack("<Q", make(w, TREES[1], 3)))  # noqa: E731
NULL = lambda w: w.alloc(bytes(8))  # noqa: E731
TEXT = lambda w: w.alloc(struct.pack("<Q", w.string("other")))  # noqa: E731
SMALL = TREES[:4]
case("?CreateXmlNode@@YAPEAVIXmlNode@@PEBD@Z", "ptr", [lambda w: [w.cstr("tag")], lambda w: [0]])
case("??0CXmlNode@@QEAA@PEBDHH@Z", "ptr", [(lambda w, a=a, c=c: [w.alloc(b"\xCD" * 0x40), w.cstr("tag"), a, c]) for a in (0, 1, 9) for c in (0, 1, 9)])
on(f"?AddRef{N}UEBAXXZ", "void", trees=SMALL)
on(f"?Release{N}UEBAXXZ", "void", references=(0, 1, 2))
on(f"?setTag{N}UEAAXPEBD@Z", "void", [b"new", 0], trees=SMALL)
case(f"?setTag{N}UEAAXPEBD@Z".replace("setTag", "isTag").replace("UEAAX", "UEBA_N"), "bool",
     [(lambda w, t=t, k=k: [make(w, t), w.cstr(k)]) for t in SMALL for k in (b"ENTITY", b"leaf", b"", b"root")])
on(f"?setContent{N}UEAAXPEBD@Z", "void", [b"new", b"", 0], trees=SMALL)
on(f"?transferContent{N}UEAAXAEA{STR}@Z", "void", TEXT, trees=SMALL)
on(f"?getAttr{N}UEBAPEBDPEBD@Z", "ptr", KEYS, trees=SMALL)
on(f"?getAttr{N}UEBAPEBDH@Z", "ptr", [0, 1, 2, 3, 9, -1], trees=SMALL)
on(f"?getAttrTag{N}UEBAPEBDH@Z", "ptr", [0, 1, 2, 3, 9, -1], trees=SMALL)
on(f"?haveAttr{N}UEBA_NPEBD@Z", "bool", KEYS, trees=SMALL)
on(f"?removeAttr{N}UEAAXPEBD@Z", "void", KEYS, trees=SMALL)
on(f"?removeAllAttributes{N}UEAAXXZ", "void", trees=SMALL)
on(f"?ReserveAttr{N}UEAAXH@Z", "void", [0, 2, 40], trees=SMALL)
on(f"?setAttrText{N}UEAAXPEBD0@Z", "void", KEYS, [b"value", 0], trees=SMALL, room=(0, 1))


def itself(w):
    """An attribute set to the value it has: nothing is done."""
    node = make(w, TREES[1])
    rows = struct.unpack("<Q", w.read(node + 0x18, 8))[0]
    return [node, w.cstr("name"), struct.unpack("<Q", w.read(rows + 8, 8))[0]]


CASES[-1]["inputs"].append(itself)
TAGS = [b"leaf", b"LEAF", b"a", b"A/b", b"a/b/C", b"b", b"a/zz", b"/leaf", b"a//b", b"", b"u"]


on(f"?findChild{N}UEAA?A{NODE}PEBD@Z", "ptr", ROOM, TAGS, trees=SMALL + TREES[4:5])
on(f"?findChild{N}UEBA?A{CONST}PEBD@Z", "ptr", ROOM, TAGS, trees=SMALL + TREES[4:5])
on(f"?findChildSafe{N}UEAA?A{NODE}PEBD@Z", "ptr", ROOM, TAGS, trees=SMALL)


def invalid(r):
    return r.m.invalid


def safe(tree, tag):
    def setup(w):
        node = make(w, tree)
        w.m.invalid = w.alloc(struct.pack("<Q", make(w, LEAF, 5)))
        return [node, w.alloc(b"\xCD" * 8), w.cstr(tag)]
    return setup


case(f"?findChildSafe{N}UEBA?A{CONST}PEBD@Z", "ptr", [safe(t, k) for t in SMALL for k in TAGS],
     fakes={"?getInvalidNode@CXmlNode@@QEBAAEBVXmlConstNodeRef@@XZ": invalid})
on(f"?addChild{N}UEAAX{NODE}@Z", "void", [OTHER, NULL], trees=SMALL, room=(0, 1))
on(f"?replaceChild{N}UEAAXH{NODE}@Z", "void", [0, 2], [OTHER, NULL], trees=TREES[2:5])
on(f"?newChild{N}UEAA?A{NODE}PEBD@Z", "ptr", ROOM, [b"new"], trees=SMALL, room=(0, 1))


def removing(which):
    def setup(w):
        node = make(w, TREES[2])
        rows = struct.unpack("<Q", w.read(node + 8, 8))[0]
        child = struct.unpack("<Q", w.read(rows + 8 * which, 8))[0] if which < 3 else make(w, LEAF)
        w.u32(child + 0x38, 2)
        return [node, w.alloc(struct.pack("<Q", child))]
    return setup


case(f"?removeChild{N}UEAAX{NODE}@Z", "void", [removing(i) for i in range(4)] + [lambda w: [make(w, LEAF), NULL(w)]])
on(f"?removeAllChildren{N}UEAAXXZ", "void")
on(f"?swapChilds{N}UEAAXHH@Z", "void", [0, 1], [0, 2], trees=TREES[2:3])
on(f"?getChildCount{N}UEBAHPEBD@Z", "u32", [b"leaf", b"A", b"u", 0, b"none"])
on(f"?getChild{N}UEAA?A{NODE}H@Z", "ptr", ROOM, [0, 1, 2], trees=TREES[2:5])
READ_ONLY = [lambda w, d=d: w.alloc(struct.pack("<Q", in_memory(w, d, 3))) for d in DOCUMENTS[:6]]
on(f"?copyAttributes{N}UEAAX{CONST}@Z", "void", [OTHER, lambda w: w.alloc(struct.pack("<Q", make(w, LEAF, 3))), *READ_ONLY], trees=SMALL, room=(0, 1))
on(f"?clone{N}UEBA?A{NODE}XZ", "ptr", ROOM)
OUTPUT = lambda w: buffer_file(w, b"", 0, capacity=9000)  # noqa: E731
FULL = lambda w: buffer_file(w, b"", 0, capacity=30)  # noqa: E731
on(f"?getXML{N}UEBA_NPEAVIFile@@H@Z", "bool", [OUTPUT, FULL], [0, 1, 3], fakes=FILLED)
on(f"?getXML{N}UEBA_NPEAVIFile@@H@Z".replace("UEBA_NPEAVIFile@@", f"UEBAXAEA{STR}"), "void", [TEXT, NULL], [0, 2], trees=TREES[:8])
on(f"?saveToFile{N}UEBA_NPEAVIFile@@@Z", "bool", [OUTPUT, FULL], trees=SMALL)


def opened(r):
    log(r, "FileOpen", r.cstr(1), r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFF)
    return r.m.opened


FILES = {"?FileOpen@CFileManager@@UEAAPEAVIFile@@PEBDH_N@Z": opened,
         "?FileClose@CFileManager@@UEAAXPEAVIFile@@@Z": lambda r: log(r, "FileClose", r.arg(1))}


def with_file(w, f):
    w.m.opened = f
    file_manager(w)
    return w.cstr("a file.xml")


on(f"?saveToFile{N}UEBA_NPEBD@Z", "bool", [lambda w: with_file(w, OUTPUT(w)), lambda w: with_file(w, 0)], trees=SMALL, fakes=FILES)

# --- the text
INPUTS = [b"", b"plain", b"<a b=\"c\" d='e'>&</a>", bytes(range(1, 256)), b"x" * 511, b"x" * 512, b"x" * 513, b"&" * 200, None]


def builder(used, room, own=1):
    """A CXmlStringBuilder with `used` of `room` bytes in use, its own buffer or one from the heap."""
    def make_one(w):
        b = w.alloc(struct.pack("<II", used, room) + bytes(0x208))
        w.u64(b + 8, b + 0x10 if own else w.alloc(b"z" * room))
        return b
    return make_one


BUILDERS = [builder(0, 512), builder(507, 512), builder(511, 512), builder(512, 512), builder(20, 700, 0), builder(699, 700, 0)]
case("??YCXmlStringBuilder@@QEAAAEAV0@PEBD@Z", "ptr", [(lambda w, b=b, s=s: [b(w), w.cstr(s)]) for b in BUILDERS for s in INPUTS[:-1]])
for name, ret in (("??YCXmlStringBuilder@@QEAAAEAV0@D@Z", "ptr"), ("?PushBack@CXmlStringBuilder@@QEAAXD@Z", "void")):
    case(name, ret, [(lambda w, b=b, c=c: [b(w), c]) for b in BUILDERS for c in (0, 65, 255)])
case("?PushAndConvertToXmlString@@YAXPEBDAEAVCXmlStringBuilder@@@Z", "void",
     [(lambda w, b=b, s=s: [0 if s is None else w.cstr(s), b(w)]) for b in BUILDERS for s in INPUTS])
case(f"?PushAndConvertToXmlString@@YAXPEBDAEA{STR}@Z", "void",
     [(lambda w, b=b, s=s: [0 if s is None else w.cstr(s), b(w)]) for b in (TEXT, NULL) for s in INPUTS])

# --- read-only documents
R = "@CReadOnlyXmlNode@@"


def set_attr(r):
    log(r, "setAttr", r.cstr(1), r.m.cstr(r.m.u64(r.arg(2))))


def doc_case(name, ret, *arguments, docs=DOCUMENTS[:12], **more):
    case(name, ret, [(lambda w, d=d, i=i: [in_memory(w, d, 2), *(a(w) if callable(a) else w.cstr(a[i % len(a)]) if isinstance(a, list) else a
                                                                   for a in arguments)]) for i, d in enumerate(docs * 3)], **more)


PATHS = [b"Entity", b"Name", b"pos/Name", b"Entity/pos", b"a/", b"/", b"", b"Name/Name"]
doc_case(f"?findChild{R}EEAA?A{NODE}PEBD@Z", "ptr", ROOM, PATHS)
doc_case(f"?findChild{R}EEBA?A{CONST}PEBD@Z", "ptr", ROOM, PATHS)
case(f"?findChildSafe{R}EEBA?A{CONST}PEBD@Z", "ptr",
     [(lambda w, d=d, t=t: (setattr(w.m, "invalid", w.alloc(struct.pack("<Q", make(w, LEAF, 5)))), [in_memory(w, d), ROOM(w), w.cstr(t)])[1])
      for d in DOCUMENTS[:6] for t in PATHS], fakes={"?getInvalidNode@CReadOnlyXmlNode@@AEBAAEBVXmlConstNodeRef@@XZ": invalid})
doc_case(f"?newChild{R}EEAA?A{NODE}PEBD@Z", "ptr", ROOM, 0)
doc_case(f"?clone{R}EEBA?A{NODE}XZ", "ptr", ROOM, fakes={"??$setAttr@PEAD@IXmlNode@@QEAAXPEBDAEBQEAD@Z": set_attr})
CONTEXT = "gs_context"


def saving(document):
    def setup(w):
        node = in_memory(w, DOCUMENTS[1])
        w.write(w.va(CONTEXT) + 0x30, w.vector([bytes([i]) for i in b"some\0text\0"]) + struct.pack("<II", 5, 300))
        if not document:
            w.u64(node + 0x30, 0)
        return [OUTPUT(w), node]
    return setup


case(f"?SaveToFile{R}SAXPEAVIFile@@PEBV1@@Z", "void", [saving(0), saving(1)] + [(lambda w, d=d: [OUTPUT(w), in_memory(w, d)]) for d in DOCUMENTS[:9]])
doc_case(f"?getXML{R}EEBAXAEA{STR}H@Z", "void", TEXT, 3)


def built(depth):
    """Nodes as InitNode makes them: arrays from new[], their count in front."""
    def node(w, at, depth):
        n = depth and rng.randrange(1, 4)
        block = w.alloc(struct.pack("<Q", n) + bytes(0x38 * n)) if n else 0
        attributes = w.alloc(16) if depth % 2 else 0
        w.write(at, struct.pack("<QQQQQQQ", vtable(w, "CReadOnlyXmlNode"), n, block + 8 if n else 0, 0, attributes, 0, 0))
        for i in range(n):
            node(w, block + 8 + 0x38 * i, depth - 1)

    def setup(w):
        rng.seed(depth)
        at = w.alloc(0x38)
        node(w, at, depth)
        return [at]
    return setup


case(f"?DestroyReadOnlyXmlNode{R}SAXPEAV1@@Z", "void", [built(d) for d in range(4)])

# --- the parser
P, I = "@XmlParser@@", "@XmlParserImp@@"
XMLS = [b"<a/>", b"<a><b>text</b> <c x='1' Y=\"2\">\r\n  more &lt;&amp; </c>\t</a>", b"<?xml version='1.0'?><!-- no --><root>x<i/>y<i>z</i></root>",
        b"<a><b></a>", b"", b"no xml", b"<a", b"<a/><b/>", b"<a>  \r\n\t </a>", b"<A " + b" ".join(b"k%d='%d'" % (i, i) for i in range(30)) + b"/>",
        b"<a>" + b"<b c='d'>e</b>" * 40 + b"</a>", b"<a>\n\n<b x=></a>", b"<a>\xc3\xa9 caf\xc3\xa9</a>"]
DOCS = [binary(d) for d in DOCUMENTS[:4]] + [b"\0\0\0\0\0"]


def parser(w, error=b"old error"):
    return w.alloc(struct.pack("<QQ", vtable(w, "XmlParser"), w.string(error)))


def implementation(w, *trees, root=1, expat=0):
    """An XmlParserImp in the middle of the elements `trees`."""
    nodes = [make(w, t, 2) for t in trees]
    return w.alloc((w.vector([struct.pack("<Q", n) for n in nodes]) if nodes else bytes(16))
                   + (w.vector([struct.pack("<Q", w.string(b"so far" if i % 2 else None)) for i in range(len(nodes))]) if nodes else bytes(16))
                   + struct.pack("<QQ", nodes[0] if nodes and root else 0, expat))


LISTS = [[], [b"Name", b"x"], [b"Name", b"x", b"name", b"y", b"z", b""]]


def attribute_list(w, items):
    return w.alloc(b"".join(struct.pack("<Q", w.cstr(i)) for i in items) + bytes(8))


for name in (f"?startElement{I}KAXPEAXPEBDPEAPEBD@Z", f"?onStartElement{I}IEAAXPEBDPEAPEBD@Z"):
    case(name, "void", [(lambda w, t=t, a=a: [implementation(w, *t), w.cstr("new"), attribute_list(w, a)]) for t in ((), SMALL[:1], SMALL[:3]) for a in LISTS])
for name in (f"?endElement{I}KAXPEAXPEBD@Z", f"?onEndElement{I}IEAAXPEBD@Z"):
    case(name, "void", [(lambda w, t=t: [implementation(w, *t), w.cstr("new")]) for t in ((), SMALL[:1], SMALL[:2], SMALL[:3])])
PIECES = [b"text", b" \t\n ", b"\r", b"  x  ", b"\x08", b"\x7f", b"\xe9", b"!"]
case(f"?characterData{I}KAXPEAXPEBDH@Z", "void",
     [(lambda w, t=t, s=s, n=n: [implementation(w, *t), w.cstr(s), min(n, len(s))]) for t in ((), SMALL[:1], SMALL[:2]) for s in PIECES for n in (0, 1, 9)]
     + [lambda w: [implementation(w, LEAF), 0, 0]])
def pieces(r):
    """Expat keeps addresses on its stack in the parser between pieces, so only the final ones reach it here. The file's pieces do."""
    log(r, "XML_Parse", r.cstr(1), r.i32(2), r.i32(3))
    return NotImplemented if r.i32(3) else 1


GOOD = [x for x in XMLS if x]
case(f"?parse{I}QEAA?A{NODE}PEBDHAEA{STR}_N@Z", "ptr",
     [(lambda w, x=x, f=f: [implementation(w, root=0), ROOM(w), w.cstr(x), len(x), TEXT(w), f]) for x in XMLS for f in (0, 1)],
     fakes={"?XML_Parse@@YAHPEAXPEBDHH@Z": pieces})
case(f"?parseBuffer{P}UEAA?A{NODE}PEBDH@Z", "ptr", [(lambda w, x=x: [parser(w), ROOM(w), w.cstr(x), len(x)]) for x in GOOD + DOCS])
case(f"?parseBuffer{P}UEAA?A{NODE}PEBD@Z", "ptr", [(lambda w, x=x: [parser(w), ROOM(w), w.cstr(x)]) for x in GOOD])
case(f"?loadReadOnlyBuffer{P}QEAA?A{NODE}PEBDH@Z", "ptr", [(lambda w, x=x: [parser(w), ROOM(w), w.cstr(x), len(x)]) for x in DOCS])

LONG = b"<a>" + b"<b c='dddddddd'>eeeeeeeeeeeeeeeeeeee</b>\n" * 1700 + b"</a>"
EXACT = b"<a>" + b" " * (0x10000 - 7) + b"</a>"  # one piece, and an empty one
case(f"?parse{P}UEAA?A{NODE}PEAVIFile@@PEBD_N@Z", "ptr",
     [(lambda w, x=x, o=o: [parser(w), ROOM(w), buffer_file(w, b"?" * o + x, o, 1), 0, 0]) for x in XMLS + DOCS + [EXACT, LONG] for o in (0, 5)]
     + [lambda w: [parser(w), ROOM(w), 0, 0, 0], lambda w: [parser(w), ROOM(w), buffer_file(w, b"\0" + bytes(0x10010), 0, 1), 0, 0]])
case(f"?parse{P}UEAA?A{NODE}PEBD0@Z", "ptr",
     [(lambda w, x=x: [parser(w), ROOM(w), with_file(w, buffer_file(w, x, 0, 1) if x is not None else 0), w.cstr("name")]) for x in (*XMLS[:4], None)], fakes=FILES)
case(f"?convertToReadOnly{P}QEAA?A{NODE}{CONST}@Z", "ptr", [lambda w: [parser(w), ROOM(w), OTHER(w)], lambda w: [parser(w), ROOM(w), NULL(w)]],
     fakes={f"?CreateReadOnlyXmlNode{R}SA?A{NODE}{CONST}@Z": lambda r: (log(r, r.m.u64(r.arg(1))), r.arg(0))[1]})
case("??1XmlParser@@UEAA@XZ", "void", [lambda w: [parser(w)], lambda w: [parser(w, None)]])
