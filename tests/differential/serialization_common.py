"""What the serialization tests share: an IFile over heap memory, the low-level allocator, and nodes in every form."""
import random
import struct
import zlib

M = "@CMemoryBufferFile@@UEAA"
READ, WRITE, SEEK = f"?Read{M}KPEAXK@Z", f"?Write{M}KPEBXK@Z", f"?Seek{M}_J_JW4ESeekMoveMode@IFileSystem@@@Z"
SIZE = f"?GetSize{M}_KXZ"
POSITION = "?GetCurrentPosition@IFile@@UEAA_JXZ"
SPACE = 0x4000


def ndfile(w, data=b"", fail=0, position=0, vtable=None):
    """An IFile the FILE fakes serve. The `fail`th access (from 1) reports one byte less, or position more, than it did.
    +8 data, +10 size, +18 position, +20 accesses to the failing one."""
    names = [None, None, READ, WRITE, SEEK, SIZE, None, None, None, None, POSITION]
    table = w.alloc(b"".join(struct.pack("<Q", w.va(n) if n else 0) for n in names))
    text = w.alloc(data + bytes(SPACE - len(data)))
    return w.alloc(struct.pack("<QQQQQ", table, text, len(data), position, fail))


def _state(r):
    return struct.unpack("<QQQQ", r.read(r.arg(0) + 8, 32))


def _failed(r, left):
    r.write(r.arg(0) + 0x20, struct.pack("<Q", max(left - 1, 0)))
    return left == 1


def _read(r):
    data, size, pos, left = _state(r)
    n = min(r.arg(2) & 0xFFFFFFFF, max(size - pos, 0))
    r.write(r.arg(1), r.read(data + pos, n))
    r.write(r.arg(0) + 0x18, struct.pack("<Q", pos + n))
    return n - _failed(r, left)


def _write(r):
    data, size, pos, left = _state(r)
    n = r.arg(2) & 0xFFFFFFFF
    r.write(data + pos, r.read(r.arg(1), n))
    r.write(r.arg(0) + 0x10, struct.pack("<QQ", max(size, pos + n), pos + n))
    return n - _failed(r, left)


def _seek(r):
    data, size, pos, left = _state(r)
    offset = r.arg(1) - (1 << 64) if r.arg(1) >> 63 else r.arg(1)
    pos = max(offset + (pos, size, 0)[r.arg(2) & 0xFFFFFFFF], 0)
    r.write(r.arg(0) + 0x18, struct.pack("<Q", pos))
    return pos + _failed(r, left)


FILE = {READ: _read, WRITE: _write, SEEK: _seek, SIZE: lambda r: _state(r)[1], POSITION: lambda r: _state(r)[2]}


def _alloc(kind):
    def model(r):
        r.m.calls.append((kind, r.arg(0) & 0xFFFFFFFF, r.arg(1) & 0xFFFFFFFF))
        return r.alloc(r.arg(0) & 0xFFFFFFFF)
    return model


def _free(r):
    r.m.calls.append(("free", r.arg(0)))
    return r.m.free(r.arg(0))


# The original has CMemMng::NMalloc and NFree inlined nearly everywhere: stand in for what they call.
HEAP = {"?Init@CMemMng@@SAXXZ": lambda r: r.write(r.m.vas["?m_bInitialized@CMemMng@@0_NA"][0], b"\x01"),
        "?Alloc@MemMngBucketAllocator@@SAPEAX_K0@Z": _alloc("bucket"),
        "?MallocAligned@MemMngLowLevelAlloc@@YAPEAXKK@Z": _alloc("low"),
        "?Free@MemMngBucketAllocator@@SAXPEAX@Z": _free, "?Free@MemMngLowLevelAlloc@@YAXPEAX@Z": _free}
REAL = ("?NMalloc@CMemMng@@SAPEAXKK@Z", "?NFree@CMemMng@@SAXPEAX@Z")


def crc(s):
    return zlib.crc32(s if isinstance(s, bytes) else s.encode())


def packed(n):
    return bytes([n]) if n < 0xFE else b"\xff" + struct.pack("<I", n)


def serialization_id(w, tag):
    """A CSerializationID: a name, or a bare id."""
    return w.alloc(struct.pack("<QQ", w.cstr(tag), crc(tag)) if isinstance(tag, str) else struct.pack("<QQ", 0, tag))


# A tree is (tag, {attribute: content}, [children]).
NAMES = ["Entity", "hidName", "Pos", "disEntityId", "text_x", "m_vecAngles", "Components", "A"]


def tree(rng, depth=3, wide=4, pool=None):
    """A random tree whose contents and subtrees repeat now and then."""
    pool = pool if pool is not None else {"content": [b"\1\2\3\4\5\6\7\x08", b"repeated content"], "node": []}
    if pool["node"] and rng.random() < 0.3:
        return rng.choice(pool["node"])
    attributes = {}
    for _ in range(rng.randrange(wide)):
        size = rng.choice((0, 1, 4, 7, 8, 9, 12, 16, 40, 0xFD, 0xFE, 300))
        content = rng.choice(pool["content"]) if rng.random() < 0.4 else rng.randbytes(size)
        pool["content"].append(content)
        attributes[crc(rng.choice(NAMES))] = content
    children = [tree(rng, depth - 1, wide, pool) for _ in range(rng.randrange(wide))] if depth else []
    node = (crc(rng.choice(NAMES)), attributes, children)
    pool["node"].append(node)
    return node


def count(node):
    return 1 + sum(count(c) for c in node[2])


def write_file(root, share=True):
    """The tree as CBinaryNode::SaveToFile(file, share) stores it (docs/serialization.md)."""
    out, nodes, contents, links = bytearray(16), [], {}, 0

    def node(n):
        nonlocal links
        if share and repr(n) in nodes:
            out.extend(b"\xfe" + struct.pack("<I", nodes.index(repr(n))))
            return
        nodes.append(repr(n))
        links += len(n[2])
        out.extend(packed(len(n[2])) + struct.pack("<I", n[0]) + packed(len(n[1])))
        for key, content in n[1].items():
            out.extend(struct.pack("<I", key))
            if share and len(content) >= 8 and content in contents:
                out.extend(b"\xfe" + struct.pack("<I", len(out) - contents[content]))
                continue
            contents.setdefault(content, len(out))
            out.extend(packed(len(content)) + content)
        for c in n[2]:
            node(c)

    node(root)
    out[:16] = struct.pack("<IHHII", 0x4643626E, 2, 0, len(nodes), links)
    return bytes(out)


def rng_for(seed):
    return random.Random(seed)


BINARY_NODE = "??_7CBinaryNode@@6B@"


def vector(w, items, spare=0):
    """An ndVector's 16 bytes over a buffer that can be freed."""
    n = len(items) + spare
    size = len(items[0]) if items else 8
    data = w.alloc(b"".join(items) + bytes(size * spare)) if n else 0
    return struct.pack("<QII", data, len(items), n << 6)


def attribute(w, key, content):
    """A CBinaryNode::CAttribute: contents of up to 8 bytes are kept inside."""
    inside = content.ljust(8, b"\0") if len(content) <= 8 else struct.pack("<Q", w.alloc(content))
    return struct.pack("<II", key, len(content)) + inside


def binary_node(w, root, spare=0):
    """A CBinaryNode tree in memory."""
    tag, attributes, children = root
    kids = vector(w, [struct.pack("<Q", binary_node(w, c, spare)) for c in children], spare)
    values = vector(w, [attribute(w, k, v) for k, v in attributes.items()], spare)
    return w.alloc(struct.pack("<QQ", w.va(BINARY_NODE), 0) + kids + struct.pack("<QQ", 0, tag) + values)


def read_only_index(w, data, cache=lambda n: (0, 0)):
    """The CReadOnlyBinaryNode_Fake index over a file in memory; returns its address and the file's. `cache` gives
    (attributes left, their offset) for a node's list of attribute offsets."""
    base = w.alloc(data)
    nodes, table = [], w.va("??_7CReadOnlyBinaryNode_Fake@@6B@")

    def size(at):
        if data[at] < 0xFE:
            return data[at], at + 1
        return struct.unpack_from("<I", data, at + 1)[0], at + 5

    def scan(at):
        """Parses the node at `at`; returns its number and what follows it."""
        if data[at] == 0xFE:
            return struct.unpack_from("<I", data, at + 1)[0], at + 5
        children, tag = size(at)
        number, (left, at) = len(nodes), size(tag + 4)
        nodes.append(None)
        attributes = [at]
        for _ in range(left):
            n, content = size(at + 4)
            at = content if data[at + 4] == 0xFE else content + n
            attributes.append(at)
        links = []
        for _ in range(children):
            link, at = scan(at)
            links.append(link)
        nodes[number] = (tag, links, attributes)
        return number, at

    end = scan(16)[1]
    where, total = [], 0
    for _, links, _ in nodes:
        where.append(total)
        total += (0x28 + 4 * len(links) + 7) & ~7
    index = w.alloc(total)
    for (tag, links, attributes), here in zip(nodes, where):
        left, at = cache(attributes)
        w.write(index + here, struct.pack("<QQQIIQ", table, 0, base + tag, len(links), left, base + at if at else 0)
                + b"".join(struct.pack("<i", where[x] - here) for x in links))
    return index, base, end


def random_cache(rng):
    """The state after some earlier search."""
    def cache(attributes):
        k = rng.randrange(len(attributes) + 1)
        return (len(attributes) - 1 - k, attributes[k]) if k < len(attributes) else (0, 0)
    return cache


# --- attributes: type -> (decorated parameter of setAttr, of getAttr, bytes, element size of a vector)
def vec(t):
    return f"V?$ndVector@{t}VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"


F2, F3, F4, I2, I3, I4 = (f"V?$ndVec_tpl@{t}$0{n}@@" for t in "MH" for n in (1, 2, 3))
SCALARS = [("_N", 1), ("D", 1), ("E", 1), ("F", 2), ("G", 2), ("H", 4), ("I", 4), ("J", 4), ("K", 4), ("_K", 8)]
CLASSES = [("V?$ndAngle@M@@", 4), ("V?$ndAngle3@M@@", 12), (F2, 8), (I2, 8), (F3, 12), (I3, 12), (F4, 16), (I4, 16),
           ("V?$Quaternion4@M@Gear@@", 16), ("VCAABBox2D@@", 16), ("VCAABBox@@", 24), ("U?$Matrix44_tpl@M@@", 64),
           ("VCStringID@@", 4), ("VCNoCaseStringID@@", 4), ("VCPathID@@", 8)]
VECTORS = [("E", 1), ("C", 1), ("G", 2), ("F", 2), ("H", 4), ("K", 4), ("_K", 8), ("M", 4), (F2, 8), (F3, 12), (I2, 8),
           (I3, 12)]
ENCODED = [v for v in VECTORS if v[0] in ("E", "G", "F", "H", "K", "_K", "M")]
PRECISE = [(F3, 12), ("VCAABBox@@", 24), ("VCAABBox2D@@", 16)]


def number(rng, size):
    """Random bytes that aren't a float's NaN."""
    words = (rng.randbytes(3) + bytes([rng.choice((0, 0x3F, 0x42, 0xC1))]) for _ in range((size + 3) // 4))
    return b"".join(words)[:size]


def getting(content, out, node):
    """Inputs of a getter: the attribute is `content(rng)`, first or later, or missing."""
    def setup(seed):
        def build(w):
            rng = rng_for(seed)
            attributes = {crc("other"): rng.randbytes(5)} if seed % 2 else {}
            if seed % 5:
                attributes[crc("Pos")] = content(rng)
            attributes[crc("last")] = b"12345678"
            return [node(w, (1, attributes, []), rng), serialization_id(w, "Pos"), *out(w, rng)]
        return build
    return [setup(i) for i in range(25)]


def new_vector(size):
    return lambda w, rng: [w.alloc(vector(w, [number(rng, size) for _ in range(rng.choice((0, 1, 4, 7, 70)))]))]


def stored_vector(size):
    def content(rng):
        n = rng.choice((0, 1, 3, 50))
        return struct.pack("<I", n) + b"".join(number(rng, size) for _ in range(n))
    return content


def raw(size):
    return lambda rng: number(rng, size)


def block(size=0x40):
    return lambda w, rng: [w.alloc(b"\xCD" * size)]


def text(rng):
    return bytes(rng.choice(b"abc_/. X") for _ in range(rng.choice((0, 1, 7, 8, 30, 300))))


def getters(names, case, node):
    """Cases for every getter of the class `names` (@CName@@); node(w, tree, rng) makes one."""
    ident = "AEBVCSerializationID@@"
    head = f"?getAttr{names}UEBA_N{ident}AEA"

    def get(name, ret, content, out):
        return case(name, ret, getting(content, out, node))
    out = [get(f"{head}{t}@Z", "bool", raw(n), block()) for t, n in SCALARS + [("M", 4)] + CLASSES]
    out += [get(f"{head}{vec(t)}@Z", "bool", stored_vector(n), new_vector(n)) for t, n in VECTORS]
    out += [get(f"?getAttrEncode64{names}UEBA_N{ident}AEA{vec(t)}@Z", "bool", stored_vector(n), new_vector(n))
            for t, n in ENCODED]
    out += [get(f"?getAttrPrecise{names}UEBA_N{ident}AEA{t}@Z", "bool", raw(n), block()) for t, n in PRECISE]
    return out + [
        get(f"{head}V?$ndStringBase@D@@@Z", "bool", lambda rng: text(rng) + b"\0",
            lambda w, rng: [w.alloc(struct.pack("<Q", w.string(rng.choice((None, "old")))))]),
        get(f"{head}PEBD@Z", "bool", lambda rng: text(rng) + b"\0", block()),
        get(f"?getAttrEncode64{names}UEBA_N{ident}AEAPEAEAEAK@Z", "bool", lambda rng: rng.randbytes(rng.randrange(20)),
            lambda w, rng: block(8)(w, rng) + block(8)(w, rng)),
        get(f"?getAttrVectorRawDataPtr{names}UEBAPEBX{ident}KAEAK@Z", "ptr", stored_vector(12),
            lambda w, rng: [12, w.alloc(bytes(8))])]


MANAGER = "?ms_instance@CFileManager@@1PEAV1@EA"
OPEN, CLOSE = "?FileOpen@CFileManager@@UEAAPEAVIFile@@PEBDH_N@Z", "?FileClose@CFileManager@@UEAAXPEAVIFile@@@Z"


def opened():
    """A file manager that opens the file at +0x10, if any, and what it was asked for."""
    def fake(r):
        r.m.calls.append(("open", r.arg(0), r.cstr(1), r.i32(2), r.arg(3) & 0xFF))
        return struct.unpack("<Q", r.read(r.arg(0) + 0x10, 8))[0]
    return fake


MANAGED = {OPEN: opened(), CLOSE: lambda r: r.m.calls.append(("close", r.arg(1)))}


def file_manager(w, file):
    """A CFileManager that opens `file` (0 for none)."""
    table = w.alloc(struct.pack("<QQQQ", 0, 0, w.va(OPEN), w.va(CLOSE)))
    w.u64(w.va(MANAGER), w.alloc(struct.pack("<QQQ", table, 0, file)))
