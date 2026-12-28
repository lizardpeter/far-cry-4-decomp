"""P0172, P0173: texts and pictures from others. Here: good ones mean what they mean to the original. Broken ones, with sanitizers: tests/untrusted/run.py."""
import struct

from session import Session
from libfixtures import CRT
from test_external_cjson import BAD, NUMBERS, TEXTS
from test_external_libpng import GRAY, GRAY_ALPHA, PALETTE, RGB, RGBA, chunk, png
import zlib

STRING, VALUE = "?parse_string@@YAPEBDPEAUcJSON@@PEBD@Z", "?parse_value@@YAPEBDPEAUcJSON@@PEBD@Z"
LOAD = "?LoadPngFromFileInMemory@@YA_NAEAUSImageInfo@@AEBVCDataBlob@@_N2@Z"
UNICODE = [b'"\\u0041\\u00e9\\u20AC\\ud83d\\uDE00"', b'"\\u007f\\u0080\\u07FF\\u0800\\uffff\\ud800\\udc00\\udbff\\udfff"', b'"\\udc00x"', b'"\\ud83dx"', b'"\\u0000x"']


class Memory(Session):
    """With the allocations that are made, and freed"""
    def __init__(self, call):
        super().__init__(call)
        self.live, self.imports, m = {}, {}, self.m

        def allocate(size):
            va = m.alloc(size + 32)
            m.write(va, b"\xDD" * size + b"\xEE" * 32)
            self.live[va] = size
            return va
        free = lambda r: r.arg(0) and self.live.pop(r.arg(0)) and 0
        self.imports = {**CRT, "malloc": lambda r: allocate(r.arg(0)), "free": free, "??3@YAXPEAX@Z": free, "??2@YAPEAX_K@Z": lambda r: allocate(r.arg(0))}
        m.use({"?NMalloc@CMemMng@@SAPEAXKK@Z": lambda r: allocate(r.arg(0) & 0xFFFFFFFF), "?NFree@CMemMng@@SAXPEAX@Z": free,
               "?FrameAlloc@CMemMng@@SAPEAXI@Z": lambda r: allocate(r.arg(0) & 0xFFFFFFFF), "?FrameFree@CMemMng@@SAXPEAX@Z": free,
               "?AddressOnStack@CMemMng@@SA_NPEAX@Z": lambda r: 0, "?AddressInFrameAlloc@CMemMng@@SA_NPEAX@Z": lambda r: 0}, None, self.imports)

    def whole(self):
        return all(self.m.read(va + n, 32) == b"\xEE" * 32 for va, n in self.live.items())

    def u64(self, va):
        return struct.unpack("<Q", self.m.read(va, 8))[0]


def tree(s, item):
    """What cJSON has made: a list of (type, text, number, name, children)"""
    out, before = [], 0
    while item:
        next_, prev, child, kind, text, whole, number, name = struct.unpack("<QQQi4xQi4xdQ", s.m.read(item, 64))
        assert prev == before
        out.append((kind, text and s.m.cstr(text), whole, number, name and s.m.cstr(name), tree(s, child)))
        before, item = item, next_
    return out


def parsed(call):
    texts = [*TEXTS, *BAD, *UNICODE, b"[" * 40 + b"1" + b"]" * 40, *(b"[" + n + b"]" for n in NUMBERS)]
    results = []
    for original in (True, False):
        got = []
        for text in texts:
            with Memory(call) as s:
                root, at = s.w.alloc(bytes(64)), s.w.alloc(text + b"\0")
                error = s.w.va("ep")
                s.w.u64(error, 0)
                end = s.run(VALUE, [root, at], "ptr", original)
                wrong = s.u64(error)
                got.append((text, end and end - at, None if end else wrong and wrong - at, tree(s, root)))
                assert original or s.whole()
        results.append(got)
    for a, b in zip(*results):
        if b"\\u123 " in a[0] or a[0] in (b'"no end',):
            continue
        assert a == b, f"{b}\n instead of the original's\n{a}"


def cut_short(call):
    for text, wanted, left in ((b'"\\u1"after"', b"", b'after"'), (b'"\\uabc\\\\"after"', b"", b'after"'), (b'"ab\\', b"ab", b""), (b'"\\u12', b"", b""),
                               (b'"\\ud83d\\u"x', b"", b"x"), (b'"a\\"b" ', b'a"b', b" ")):
        with Memory(call) as s:
            item, at = s.w.alloc(bytes(64)), s.w.alloc(text + b"\0")
            end = s.run(STRING, [item, at], "ptr")
            assert s.whole() and s.m.cstr(end) == left and s.m.cstr(s.u64(item + 0x20)) == wanted, (text, s.m.cstr(s.u64(item + 0x20)), s.m.cstr(end))


TEXTS_OF = [chunk(b"tEXt", b"Title\0A picture"), chunk(b"tEXt", b"Empty\0"), chunk(b"zTXt", b"Comment\0\0" + zlib.compress(b"many words, " * 30))]


def load(call, data, rgb, pixels, original):
    with Memory(call) as s:
        w, m = s.w, s.m
        image, blob = w.alloc(b"\x77" * 0x1C + bytes(0x14)), w.alloc(struct.pack("<QI4x", w.alloc(data), len(data)))
        good = s.run(LOAD, [image, blob, int(rgb), int(pixels)], "u32", original) & 0xFF
        assert original or s.whole()
        if not good:
            assert original or not s.live, f"left behind: {s.live}"
            return None
        at, width, height, channels, depth = struct.unpack("<QIIII", m.read(image, 24))
        raw = m.read(at, width * height * channels) if at else None
        entries, count = s.u64(image + 0x20), struct.unpack("<I", m.read(image + 0x28, 4))[0]
        texts = []
        for i in range(count):
            both = [s.u64(entries + 16 * i + 8 * k) for k in (0, 1)]
            texts.append(tuple(m.cstr(p + 0x18) if p else b"" for p in both))
        return width, height, channels, depth, raw, texts


def pictures(call):
    for name, data in (("gray", png(GRAY, 8)), ("rgb", png(RGB, 8, middle=TEXTS_OF)), ("rgba", png(RGBA, 8, width=40, height=30)),
                       ("interlaced", png(RGBA, 8, interlace=1, width=21)), ("with a palette", png(RGB, 8, colors=5)),
                       ("tRNS", png(RGB, 8, middle=[chunk(b"tRNS", bytes(6))])), ("unknown", png(RGB, 8, middle=[chunk(b"teSt", b"abc")]))):
        for rgb, pixels in ((False, True), (True, True), (False, False)):
            theirs, ours = (load(call, data, rgb, pixels, o) for o in (True, False))
            assert theirs and ours == theirs, f"{name}, {rgb}, {pixels}: {ours} instead of {theirs}"
            assert (ours[4] is not None) == pixels
    good = png(RGB, 8)
    for name, data in (("palette", png(PALETTE, 8)), ("gray and alpha", png(GRAY_ALPHA, 8)), ("16 bits", png(RGB, 16)), ("1 bit", png(GRAY, 1)), ("no PNG", b"GIF89a" + good[6:]),
                       ("nothing", b""), ("cut", good[:-40]), ("a wrong sum", good[:40] + b"\0" + good[41:]),
                       ("too large", png(RGB, 8, header=struct.pack(">IIBBBBB", 0x10000, 0x10000, 8, 2, 0, 0, 0))),
                       ("no lines", png(RGB, 8, header=struct.pack(">IIBBBBB", 13, 0, 8, 2, 0, 0, 0)))):
        assert load(call, data, False, True, False) is None, name


CASES = [{"name": VALUE, "ret": "ptr", "check": parsed}, {"name": STRING, "ret": "ptr", "check": cut_short}, {"name": LOAD, "ret": "u32", "check": pictures}]
