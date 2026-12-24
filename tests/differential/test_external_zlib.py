"""zlib 1.2.3 (libpng, CCompressedFile) and 1.2.5 (Quazal): src/external/zlib-1.2.3, zlib-1.2.5"""
import random
import struct
import zlib

from libfixtures import CRT, Scene, cases

rng = random.Random(123)
WORDS = b"the quick brown fox jumps over lazy dogs again and once more ".split()
TEXT = b" ".join(rng.choice(WORDS) for _ in range(260))
NOISE = bytes(rng.getrandbits(8) for _ in range(900))
RUNS = b"".join(bytes([rng.randrange(4)]) * rng.randrange(1, 300) for _ in range(12))
SKEWED = bytes(int(rng.expovariate(0.09)) & 0xFF for _ in range(2600))
MIXED = TEXT[:700] + NOISE[:300] + RUNS + TEXT[300:900] + SKEWED[:500]
NO_FLUSH, PARTIAL, SYNC, FULL, FINISH = 0, 1, 2, 3, 4


def stream(w, data=b"", room=0):
    s, i, o = w.alloc(0x58), w.alloc(data), w.alloc(room)
    w.write(s, struct.pack("<QIIQII", i, len(data), 0, o, room, 0))
    return s


def deflating(prefix, data, level=6, window=15, memory=8, strategy=0, steps=((None, None, FINISH),), end=False, again=False):
    """`steps`: (input bytes given, output room given, flush) for each call of deflate."""
    def play(w, call):
        s = stream(w, data, len(data) * 2 + 600)
        version = w.cstr("1.2.3" if not prefix else "1.2.5")
        call(prefix + "deflateInit2_", [s, level, 8, window, memory, strategy, version, 0x58])
        at = 0
        for given, room, flush in steps:
            given = len(data) - at if given is None else given
            w.u32(s + 8, given)
            at += given
            if room is not None:
                w.u32(s + 0x18, room)
            call(prefix + "deflate", [s, flush])
        if again:
            call(prefix + "deflateReset", [s])
        if end:
            call(prefix + "deflateEnd", [s])
    return Scene(play)


def inflating(prefix, packed, window=15, steps=((None, None, SYNC),), size=9000, end=False, init=False):
    def play(w, call):
        s = stream(w, packed, size)
        version = w.cstr("1.2.3" if not prefix else "1.2.5")
        if init:
            call(prefix + "inflateInit_", [s, version, 0x58])
        else:
            call(prefix + "inflateInit2_", [s, window & 0xFFFFFFFF, version, 0x58])
        at = 0
        for given, room, flush in steps:
            given = len(packed) - at if given is None else min(given, len(packed) - at)
            w.u32(s + 8, given)
            at += given
            if room is not None:
                w.u32(s + 0x18, room)
            call(prefix + "inflate", [s, flush])
        if end:
            call(prefix + "inflateEnd", [s])
    return Scene(play)


def packed(data, level=6, wbits=15, strategy=0, cut=None):
    c = zlib.compressobj(level, zlib.DEFLATED, wbits, 8, strategy)
    if cut:
        return c.compress(data[:cut]) + c.flush(zlib.Z_FULL_FLUSH) + c.compress(data[cut:]) + c.flush()
    return c.compress(data) + c.flush()


def damaged(data, at, value):
    return data[:at] + bytes([value]) + data[at + 1:]


SLICED = tuple((97, None, NO_FLUSH) for _ in range(14)) + ((None, None, FINISH),)
STARVED = ((None, 40, NO_FLUSH), (0, 7, SYNC), (0, 300, SYNC), (0, 9000, FINISH))


def scenes(p):
    small = 9  # a window the data doesn't fit in
    return {
        "text": deflating(p, TEXT, end=True, again=True),
        "best": deflating(p, MIXED, 9, end=True),
        "fast": deflating(p, MIXED, 1, end=True),
        "three": deflating(p, TEXT, 3),
        "stored": deflating(p, MIXED, 0, window=small, memory=1, steps=SLICED),
        "slide": deflating(p, MIXED + TEXT, 6, window=small, memory=1, steps=SLICED),
        "slidefast": deflating(p, MIXED + TEXT, 2, window=small, memory=1, steps=SLICED),
        "noise": deflating(p, NOISE, 6, window=-12 & 0xFFFFFFFF),
        "skewed": deflating(p, SKEWED, 5, strategy=1),
        "filtered": deflating(p, TEXT + SKEWED[:900], 6, strategy=1),
        "huffman": deflating(p, SKEWED, 6, strategy=2, window=31, end=True),
        "rle": deflating(p, RUNS + TEXT[:300], 6, strategy=3),
        "rlefast": deflating(p, RUNS + TEXT[:300], 1, strategy=3),
        "fixed": deflating(p, TEXT[:500], 6, strategy=4),
        "flushes": deflating(p, MIXED, 6, steps=((500, None, PARTIAL), (300, None, SYNC), (400, None, FULL),
                                                  (0, None, SYNC), (None, None, FINISH))),
        "starved": deflating(p, MIXED, 7, steps=STARVED),
        "empty": deflating(p, b"", 6),
        "un_text": inflating(p, packed(TEXT), end=True, init=True),
        "un_mixed": inflating(p, packed(MIXED, 9)),
        "un_fixed": inflating(p, packed(TEXT[:300], strategy=4)),
        "un_stored": inflating(p, packed(MIXED, 0), steps=((400, None, SYNC), (3, None, SYNC), (None, None, SYNC))),
        "un_raw": inflating(p, packed(SKEWED, wbits=-15), -15),
        "un_gzip": inflating(p, packed(MIXED, wbits=31, cut=900), 47),
        "un_slices": inflating(p, packed(MIXED + TEXT, wbits=small), small + 0, steps=tuple(
            (61, 350 + 20 * i, SYNC) for i in range(24)) + ((None, 5000, FINISH),)),
        "un_drip": inflating(p, packed(TEXT[:60]), steps=((1, None, NO_FLUSH),) * 90),
        "un_room": inflating(p, packed(MIXED), steps=((None, 100, SYNC), (0, 0, SYNC), (0, 900, SYNC), (0, 9000, FINISH))),
        "bad_header": inflating(p, b"\x79\x9c" + packed(TEXT)[2:]),
        "bad_window": inflating(p, packed(TEXT), 9),
        "bad_check": inflating(p, packed(TEXT)[:-1] + b"\x55"),
        "bad_block": inflating(p, b"\x78\x9c\x07" + bytes(30)),
        "bad_stored": inflating(p, b"\x78\x9c\x01\x05\x00\x05\x00hello" + bytes(20)),
        "bad_codes": inflating(p, damaged(packed(TEXT), 3, 0xFF)),
        "bad_middle": inflating(p, damaged(packed(MIXED), 400, 0x3C)),
    }


HOME = {name: file for file, names in {  # statics whose names both versions have
    "crc32": "crc_table",
    "deflate": "configuration_table",
    "inflate": "?lenfix@?1??fixedtables@@9@9 ?distfix@?1??fixedtables@@9@9",
    "trees": "base_dist base_length bl_order extra_blbits extra_dbits extra_lbits static_bl_desc static_d_desc static_dtree "
             "static_l_desc static_ltree",
}.items() for name in names.split()}


def called(p, name):
    return f"zlib-{'1.2.5' if p else '1.2.3'}/{HOME[name]}:{name}" if name in HOME else p + name


def checksum(p, name):
    def make(start, data, skew):
        def setup(w):
            va = w.alloc(bytes(skew) + data) + skew if data is not None else 0
            return [start, va, len(data or b"")]
        return setup
    big = bytes(rng.getrandbits(8) for _ in range(5552 * 2 + 21))
    datas = [None, b"", b"a", NOISE[:15], NOISE[:16], NOISE[:17], NOISE[:63], TEXT, b"\xFF" * 6000, big]
    return {"name": p + name, "ret": "u32", "inputs": [
        make(start, d, skew) for start in (0, 1, 0xFFF0FFF0, 0xDEADBEEF) for d in datas for skew in (0, 1, 7)]}


def init(p):
    """deflateInit_, which only passes its arguments on, and what the two Init functions refuse"""
    def make(level, version, size, no_stream=False):
        return lambda w: [0 if no_stream else stream(w), level & 0xFFFFFFFF, w.cstr(version) if version else 0, size]
    levels = [make(n, "1.2.x", 0x58) for n in (-2, -1, 0, 1, 5, 9, 10)]
    return [make(6, None, 0x58), make(6, "0.9", 0x58), make(6, "1.2.3", 0x57), make(6, "1", 0x58, True)] + levels


def init2(p):
    def make(level, method, window, memory, strategy):
        return lambda w: [stream(w), level & 0xFFFFFFFF, method, window & 0xFFFFFFFF, memory, strategy, w.cstr("1"), 0x58]
    return [make(*a) for a in ((6, 7, 15, 8, 0), (6, 8, 7, 8, 0), (6, 8, 16, 8, 0), (6, 8, 32, 8, 0), (6, 8, 8, 8, 0),
                               (6, 8, -8, 8, 0), (6, 8, 15, 0, 0), (6, 8, 15, 10, 0), (6, 8, 15, 9, 4), (6, 8, 15, 9, 5),
                               (-1, 8, 25, 1, 3), (6, 8, -16, 8, 0))]


def broken(p, name, *rest):
    """Streams that a function has to refuse."""
    def empty(w):
        return [stream(w), *rest]

    def without_free(w):
        s = stream(w)
        w.u64(s + 0x28, w.alloc(0x3000))
        return [s, *rest]
    return [lambda w: [0, *rest], empty, without_free]


def tables():
    """inflate_table on code lengths of our own: complete, incomplete, over-subscribed, none, one."""
    def make(kind, lengths, bits, room):
        def setup(w):
            table = w.alloc(w.alloc(4 * room).to_bytes(8, "little"))
            return [kind, w.alloc(struct.pack(f"<{len(lengths)}H", *lengths)), len(lengths), table,
                    w.alloc(struct.pack("<I", bits)), w.alloc(2 * 320)]
        return setup
    sets = [[0] * 19, [1] + [0] * 18, [1, 1], [1, 1, 1], [2, 2, 2], [15] * 30, [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
            [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15], [2, 0, 0, 0, 0], [7] * 128, [7] * 127, [9, 1, 2, 3, 4, 5, 6, 7, 8]]
    return [make(kind, s, bits, 2048) for s in sets for kind in (0, 1, 2) if len(s) <= (19, 286, 30)[kind] for bits in (1, 7, 9)]


SCENES = {"zlib-1.2.3": scenes(""), "zlib-1.2.5": scenes("quazal_")}
OWN = {p + n for p in ("", "quazal_") for n in ("deflateInit_", "crc32", "adler32")}
CASES = []
for library, prefix in (("zlib-1.2.3", ""), ("zlib-1.2.5", "quazal_")):
    CASES += cases(library, SCENES[library], {
        prefix + "inflate_table": tables(),
        prefix + "deflateInit2_": init2(prefix),
        prefix + "deflate": broken(prefix, "deflate", 0) + broken(prefix, "deflate", 5),
        prefix + "inflate": broken(prefix, "inflate", 0)[:2],
        prefix + "inflateEnd": broken(prefix, "inflateEnd"),
        prefix + "inflateReset": broken(prefix, "inflateReset")[:2],
        prefix + "deflateReset": broken(prefix, "deflateReset"),
        prefix + "deflateEnd": broken(prefix, "deflateEnd")[:2],
    })
    CASES.append({"name": prefix + "deflateInit_", "ret": "u32", "imports": CRT, "inputs": init(prefix)})
    CASES += [checksum(prefix, "crc32"), checksum(prefix, "adler32")]

TABLES = {"_dist_code": 512, "_length_code": 256, "base_dist": 120, "base_length": 116, "bl_order": 19,
          "extra_blbits": 76, "extra_dbits": 120, "extra_lbits": 116, "static_dtree": 120, "static_ltree": 288 * 4,
          "crc_table": 8 * 1024, "?lenfix@?1??fixedtables@@9@9": 2048, "?distfix@?1??fixedtables@@9@9": 128}
LOCAL = {"?dbase@?1??%sinflate_table@@9@9": 64, "?dext@?1??%sinflate_table@@9@9": 64,
         "?lbase@?1??%sinflate_table@@9@9": 62, "?lext@?1??%sinflate_table@@9@9": 62,
         "?order@?1??%sinflate@@9@9": 38, "?my_version@?1??%sdeflateInit2_@@9@9": 6}
DATA = [{"name": called(p, n), "size": size} for p in ("", "quazal_") for n, size in TABLES.items()]
DATA += [{"name": n % p, "size": size} for p in ("", "quazal_") for n, size in LOCAL.items()]
DATA += [{"name": "zlib-1.2.3/deflate:deflate_copyright", "size": 53},
         {"name": "zlib-1.2.3/inftrees:inflate_copyright", "size": 47},
         {"name": "quazal_deflate_copyright", "size": 69}, {"name": "quazal_inflate_copyright", "size": 47}]
