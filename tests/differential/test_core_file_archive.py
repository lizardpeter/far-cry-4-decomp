"""code/core/file/archive.cpp"""
import random
import struct
import zlib

from filefixtures import FILLED, LOCKS, archive, buffer_file, fat, fat_items, file_manager, item, lzo, vtable

rng = random.Random(11)
NAMES = [b"a.xbt", b"b.XBG", b"dir\\c", b"dir.x\\d", b"e.xbt.tmp", b"", b"zz.a", b"A.XBT"]
CRCS = [0, 1, 2**32 - 1, 2**32, 2**63, 2**64 - 1] + [rng.getrandbits(64) for _ in range(20)]
CRCS += [CRCS[-1] ^ 1, CRCS[-1] ^ 2**40]
SUB = [rng.getrandbits(64) for _ in range(12)]
ENTRIES = [(c, rng.getrandbits(34), rng.getrandbits(30), rng.choice((0, rng.getrandbits(30))), rng.randrange(3)) for c in CRCS]
SUBS = [(5, [(c, 4 * i + 1, i, 0, 0) for i, c in enumerate(SUB[:5])]), (6, []),
        (7, [(c, 4 * i + 3, i, 9, 1) for i, c in enumerate(SUB[5:])] + [(CRCS[7], 1, 2, 3, 0)])]
KEYS = CRCS + SUB + [3, 2**33, CRCS[8] + 1, CRCS[9] - 1]
KINDS = [dict(), dict(entries=ENTRIES), dict(entries=ENTRIES[:1]), dict(entries=ENTRIES, sub=SUBS),
         dict(entries=ENTRIES, sub=SUBS, use_sub=0), dict(sub=SUBS), dict(use_sub=1)]
DISABLED = "?ms_disableSubFat@CNomadArchive@@0_NA"
V = "V?$ndVector@"
T = "VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
FATS, FREES, SHADOWS = f"{V}VCFatItem@CNomadArchive@@{T}", f"{V}UCFreeItem@CNomadArchive@@{T}", f"{V}UCShadowItem@CNomadArchive@@{T}"
CASES = []


def case(name, ret, inputs, **more):
    more.setdefault("observe", LOCKS)
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def lookup(name, ret, *rest, ref=False):
    case(name, ret, [(lambda w, k=k, key=key: [archive(w, **k), w.alloc(struct.pack("<Q", key)) if ref else key,
                                              *(r(w) if callable(r) else r for r in rest)])
                     for k in KINDS for key in KEYS])


OUT = lambda w: w.alloc(b"\xCD" * 0x14)  # noqa: E731
lookup("?FindFatItemNoSubfat@CNomadArchive@@AEBA_N_KAEAVCFatItem@1@@Z", "bool", OUT)
lookup("?FindSubFatItem@CNomadArchive@@AEBAPEBVCFatItem@1@_K@Z", "ptr")
lookup("?FindFatItem@CNomadArchive@@AEBA_N_KAEAVCFatItem@1@@Z", "bool", OUT)
lookup("?FileExists@CNomadArchive@@QEAA_NAEBVCPathID@@@Z", "bool", ref=True)
NFO = [(c, rng.choice(NAMES + [None]), i) for i, c in enumerate(CRCS)]
case("?GetFileName@CNomadArchive@@QEBAPEBD_K@Z", "ptr",
     [(lambda w, n=n, key=key: [archive(w, nfo=NFO[:n]), key]) for n in (1, 2, 7, len(NFO)) for key in KEYS
      # the empty string is each side's own: any other name has to be the archive's
      if not any(c == key and name is None for c, name, _ in NFO[:n])]
     + [lambda w: [archive(w), 5]])

# --- opening files
PLAIN = bytes(rng.choice(b"abcdefgh") for _ in range(200))
DAT = b"\x11" * 50 + PLAIN + b"\x22" * 30
Z, L = zlib.compress(PLAIN)[2:-4], lzo(PLAIN)
DAT_BYTES = b"pad" + PLAIN + Z + L + b"end"
AT = {"plain": (3, 200, 0, 0), "zlib": (203, len(Z), 200, 2), "lzo": (203 + len(Z), len(L), 200, 1),
      "broken": (3, 100, 200, 1), "grows": (3, 201, 200, 2), "cut": (len(DAT_BYTES) - 5, 50, 200, 2), "unknown": (3, 20, 200, 3),
      "empty": (3, 0, 0, 0), "raw type": (3, 9, 0, 1)}
FILES = [(100 + i, *at) for i, at in enumerate(AT.values())]


def unpack(kind):
    """The packers themselves are other files': what they are asked for is compared, and what they say is varied."""
    def fake(r):
        r.m.calls.append((kind, r.arg(1) & 0xFFFFFFFF, r.arg(2) - r.arg(0), r.arg(3) & 0xFFFFFFFF, bytes(r.read(r.arg(2), 5))))
        r.write(r.arg(0), b"unpacked by " + kind)
        return int(r.read(r.arg(2), 1) != b"p"[:1] and (r.arg(3) & 0xFFFFFFFF) != 100)
    return fake


UNPACK = {"?LZMA_DecompressInPlace@@YA_NPEAXK0K0K@Z": unpack(b"lzma"), "?LZO_DecompressInPlace@@YA_NPEAXK0K@Z": unpack(b"lzo"),
          "?EdgeZlib_DecompressInPlace@@YA_NPEAXK0K@Z": unpack(b"zlib")}
OPENED = lambda w: archive(w, FILES + [(300, 3, 40, 200, 0)], dat=buffer_file(w, DAT_BYTES), sub=[(1, [(200, 53, 9)])])  # noqa: E731
IDS = [f[0] for f in FILES] + [200, 201, 300]
for name in ("?FileOpen@CNomadArchive@@QEAAPEAVIFile@@AEBVCPathID@@@Z", "?FileOpenRaw@CNomadArchive@@QEAAPEAVIFile@@AEBVCPathID@@@Z"):
    case(name, "ptr", [(lambda w, k=k: [OPENED(w), w.alloc(struct.pack("<Q", k))]) for k in IDS], fakes=UNPACK)
case("?FileOpen@CNomadArchive@@IEAAPEAVIFile@@AEBVCPathID@@_N@Z", "ptr",
     [(lambda w, k=k, raw=raw: [OPENED(w), w.alloc(struct.pack("<Q", k)), raw]) for k in IDS for raw in (0, 1)], fakes=UNPACK)
case("?CreateIFileFor@CNomadArchive@@IEAAPEAVIFile@@_KAEBVCFatItem@1@_N@Z", "ptr",
     [(lambda w, f=f, raw=raw, at=at: [OPENED(w), at, w.alloc(item(*f)), raw]) for f in FILES for raw in (0, 1)
      for at in (0, 60)], fakes=UNPACK)
case("?Decompress@CNomadArchive@@IEAAPEAVIFile@@PEAV2@KK@Z", "ptr",
     [(lambda w, n=n, u=u, k=k, a=a: [archive(w), buffer_file(w, DAT_BYTES[:n], a), u, k]) for n in (0, 1, 99, 100)
      for u in (0, 98, 99, 100, 5000) for k in range(4) for a in (0, 1)], fakes=UNPACK)
case("?Read@CNomadArchive@@QEAAKPEAX_KK@Z", "u32",
     [(lambda w, o=o, n=n: [archive(w, dat=buffer_file(w, DAT_BYTES)), w.alloc(600), o, n]) for o in (0, 5, 400, 9999) for n in (0, 9, 500)])


# --- the .fat
def random_items(n, size=20):
    r = random.Random(n)
    return b"".join(r.getrandbits(8 * size).to_bytes(size, "little") for _ in range(n))


SHADOW, FREE = [(1, 2), (3, 2**40)], [(900, 8), (5, 6), (2**40, 1), (5, 5), (77, 3)]
LISTS = [dict(), dict(shadow=SHADOW), dict(free=FREE), dict(shadow=SHADOW * 5, free=FREE * 9)]
CASES_OF_FAT = [fat(random_items(n), v, p, 2, **li) for v in (0, 1, 2, 3, 6, 8, 9, 10) for p in (0, 1, 2, 3, 4)
                for n, li in ((0, LISTS[0]), (3, LISTS[1]), (9, LISTS[3]))]
OLD = [fat(random_items(n, s), v, p, 1, size=s, **LISTS[n % 4]) for v, s in ((2, 24), (3, 24), (4, 24), (5, 16), (7, 24))
       for p in (0, 1, 2) for n in (0, 1, 6)]
HEADERS = CASES_OF_FAT + [fat(subs=[b""] * k, platform=p, compression=c) for k in (0, 1, 4) for p, c in ((1, 0), (255, 2**24 - 1))]
HEADERS += [fat(magic=1), b"", b"2TAF", fat()[:9], fat()[:13], fat()[:17]]


def nfo_size(w):
    return buffer_file(w, b"")


case("?ReadFatHeader@CNomadArchive@@AEBAXPEAVIFile@@AEAUSFatHeader@1@_N@Z", "void",
     [(lambda w, h=h, r=r, d=d: (w.u8(w.va(DISABLED), d), [archive(w), buffer_file(w, h), w.alloc(b"\xCD" * 0x18), r])[1])
      for h in HEADERS for r in (0, 1) for d in (0, 1)])
BODY = {2: 8, 3: 12, 4: 12, 5: 12, 6: 12, 7: 12, 8: 12, 9: 20}
BODIES = [(struct.unpack_from("<I", f, 4)[0], f) for f in CASES_OF_FAT + OLD]


def items_input(version, data, platform, old):
    def setup(w):
        return [archive(w), buffer_file(w, data, BODY.get(version, 8)),
                w.alloc(w.vector([bytes([9]) * 20] * old)), version, platform]
    return setup


case(f"?ReadFatItems@CNomadArchive@@AEBAXPEAVIFile@@AEA{FATS}KE@Z", "void",
     [items_input(v, f, p, old) for v, f in BODIES for p in (0, 1, 2, 3, 4) for old in (0, 4)])
case(f"?ReadFat@CNomadArchive@@AEBAXPEAVIFile@@AEA{FATS}AEA{FREES}AEA{SHADOWS}AEBUSFatHeader@1@@Z", "void",
     [(lambda w, v=v, f=f, k=k: [archive(w), buffer_file(w, f, BODY.get(v, 8)), w.alloc(16),
                                 w.alloc(w.vector([bytes(16)] * k)), w.alloc(w.vector([b"\1" * 16] * k)),
                                 w.alloc(struct.pack("<IBBxxIII", v, 0, 1, 2, 0, 0) + bytes(4))])
      for v, f in BODIES for k in (0, 2)])

PARTS = [b"".join(fat_items(ENTRIES[i::3])) for i in range(3)]
NEW = [fat(PARTS[0], subs=PARTS[1:], free=FREE, shadow=SHADOW), fat(PARTS[0], free=FREE), fat(PARTS[1], subs=[b""]),
       fat(b"".join(fat_items(ENTRIES)) * 3, subs=[PARTS[2]] * 3, free=FREE * 9)]
VERSIONS = [fat(PARTS[1], platform=p, compression=c, subs=[PARTS[2]] if p % 2 else []) for p in (0, 1, 2, 3, 4, 5, 6)
            for c in range(6)]


def construct(data, write, disabled=0, dat=True):
    def setup(w):
        file_manager(w)
        w.u8(w.va(DISABLED), disabled)
        f = 0 if data is None else buffer_file(w, data)
        return [w.alloc(b"\xCD" * 0x108), w.cstr("worlds\\x.dat"), write, f, 0x1234 if dat else 0, 0x5678]
    return setup


case("??0CNomadArchive@@QEAA@PEBD_NPEAVIFile@@22@Z", "ptr",
     [construct(d, wr, dis) for d in NEW + [None, b"", fat(version=10)] for wr in (0, 1) for dis in (0, 1)]
     + [construct(d, wr) for d in VERSIONS + CASES_OF_FAT[::4] + OLD[::4] for wr in (0, 1)])


def full(w, **k):
    file_manager(w)
    return archive(w, ENTRIES[:3], dat=buffer_file(w, b"d"), sub=SUBS * 2, nfo=NFO[:4], free=FREE, shadow=SHADOW,
                   fat_file=buffer_file(w, b"f") if k.get("fat") else 0, nfo_file=buffer_file(w, b"n") if k.get("fat") else 0,
                   owner=k.get("owner", 1))


case("??1CNomadArchive@@QEAA@XZ", "void",
     [lambda w: [full(w)], lambda w: [full(w, fat=1)], lambda w: [full(w, owner=0)], lambda w: (file_manager(w), [archive(w)])[1],
      lambda w: (w.u8(w.va(DISABLED), 1), [full(w)])[1]])
SAVED = [dict(entries=ENTRIES[:n], header=(9, 0, p, c, 3, 4), shadow=s, free=f)
         for n, s, f in ((0, (), ()), (5, SHADOW, ()), (28, SHADOW, FREE)) for p, c in ((0, 0), (1, 3), (2, 4), (3, 0xABCDEF), (4, 1))]
TARGET = lambda w: buffer_file(w, b"old!", 0, capacity=2000)  # noqa: E731
case("?WriteFatHeader@CNomadArchive@@AEAAXPEAVIFile@@@Z", "void", [(lambda w, k=k: [archive(w, **k), TARGET(w)]) for k in SAVED])
case("?SaveFat@CNomadArchive@@QEAAXPEAVIFile@@PEBD@Z", "void", [(lambda w, k=k: [archive(w, **k), TARGET(w), 0]) for k in SAVED])
case(f"?WriteFatItems@CNomadArchive@@AEAAXPEAVIFile@@AEB{FATS}@Z", "void",
     [(lambda w, k=k, n=n: [archive(w, **k), TARGET(w), w.alloc(w.vector(fat_items(ENTRIES[:n])))]) for k in SAVED[:5]
      for n in (0, 1, 13)])
case(f"?WriteFat@CNomadArchive@@AEAAXPEAVIFile@@AEB{FATS}AEB{FREES}AEB{SHADOWS}@Z", "void",
     [(lambda w, k=k, n=n: [archive(w, **k), TARGET(w), w.alloc(w.vector(fat_items(ENTRIES[:n]))),
                            w.alloc(w.vector([struct.pack("<QQ", *f) for f in FREE[:n]])),
                            w.alloc(w.vector([struct.pack("<QQ", *s) for s in SHADOW[:n]]))]) for k in SAVED[:5]
      for n in (0, 1, 5)])


# --- the parts of the index loaded later
def sub_fat(subs, key, disabled, spare=0):
    def setup(w):
        w.u8(w.va(DISABLED), disabled)
        a = archive(w, sub=subs)
        if spare:  # there is room already
            w.write(a, w.read(a, 16)[:12] + struct.pack("<I", len(subs) + 1 << 6))
            rows = struct.unpack("<Q", w.read(a, 8))[0]
            w.u64(a, w.alloc(w.read(rows, 24 * len(subs)) + b"\xCC" * 24) if subs else w.alloc(b"\xCC" * 24))
        return [a, w.alloc(struct.pack("<Q", key)), w.alloc(struct.pack("<I", 2) + item(3) + item(4)), 44]
    return setup


SUB_CASES = [sub_fat(s, k, d) for s in ((), SUBS[:1], SUBS, SUBS * 3) for k in (5, 6, 7) for d in (0, 1)]
SUB_CASES += [sub_fat(s, 6, 0, 1) for s in ((), SUBS)]
case("?AddSubFat@CNomadArchive@@QEAAXAEBVCPathID@@PEAXK@Z", "void", SUB_CASES, fakes=FILLED)
case("?RemoveSubFat@CNomadArchive@@QEAAXAEBVCPathID@@@Z", "void", SUB_CASES)

# --- adding files, listing them
ADDED = "?AddFileAndFileName@CNomadArchive@@AEAA_NVCPathID@@PEBD1PEAXAEBVCFatFileInfo@1@_K_N@Z"


def added(r):
    r.m.calls.append((r.arg(1), r.cstr(2), r.arg(4),  # nothing uses the fourth, so the compiler needn't pass it
                       bytes(r.read(r.arg(5), 20)), r.arg(6), r.arg(7) & 0xFF))
    return r.arg(6) & 1




def add(key, size, overwrite, free=(), entries=ENTRIES[8:20], file=b"0123456789" * 6, capacity=None, sequential=0, at=0, name=b"New Name"):
    """One file more. The .dat is a buffer; it takes no more than its capacity."""
    def setup(w):
        file_manager(w, [(1, 0x500)])
        dat = buffer_file(w, file, 0, capacity=len(file) + 80 if capacity is None else capacity)
        if sequential:
            dat = w.alloc(struct.pack("<QB7xQQIIQ", vtable(w, "CSequentialWriter"), 0, dat, len(file), 0, 64, w.alloc(64)))
        a = archive(w, [*entries, (KEY, 20, 12, 40, 2)], dat=dat, nfo=[(c, b"n%d" % i, i) for i, c in enumerate([e[0] for e in entries] + [KEY])],
                    free=free)
        return [a, key, w.cstr(name) if name is not None else 0, 0, w.cstr(bytes(range(65, 65 + size)) if size < 50 else b""),
                w.alloc(item(0x1234, at, size, 99, 1)), 2**40 + 7, overwrite]
    return setup


KEY = 0x5000_0000_1234_5678
FREED = [(4, 3), (9, 8), (30, 20)]
case(ADDED, "bool",
     [add(k, n, o, free) for k in (KEY, KEY + 1, 0, 2**64 - 1, KEY ^ 2**33) for n in (0, 5, 8, 12, 13, 20, 21) for o in (0, 1)
      for free in ((), FREED)]
     + [add(k, 8, 1, FREED, entries=[], capacity=62, at=2**34 - 1) for k in (KEY, KEY + 1)]
     + [add(k, 12, 1, capacity=25, file=b"12345") for k in (KEY, KEY + 1)]
     + [add(KEY - 1, n, 0, FREED, sequential=1, name=None) for n in (5, 8)], fakes=FILLED)
case("?AddFile@CNomadArchive@@QEAA_NPEBDPEAXAEBVCFatFileInfo@1@_K@Z", "bool",
     [(lambda w, n=n, t=t: (file_manager(w), [archive(w), w.cstr(n), 0x777, w.alloc(item(9, 5, 7, 8, 1)), t])[1])
      for n in (b"A/b\\c.TGA", b"", b"x" * 100) for t in (0, 1, 2**40 + 1)], fakes={ADDED: added})
case("?AddFileNotCompressed@CNomadArchive@@QEAA_NPEBDPEAXK_K@Z", "bool",
     [(lambda w, n=n, s=s: (file_manager(w), [archive(w), w.cstr(n), 0x777, s, 2**40 + 1])[1]) for n in (b"A/b\\c.TGA", b"q")
      for s in (0, 5, 2**30 - 1, 2**30, 2**32 - 1)], fakes={ADDED: added})
SORTED = [(10, b"b.xbt"), (11, b"a.xbt"), (12, b"A.XBG"), (13, None), (14, b"noext"), (15, b"x.a.b"), (16, b"dir.q\\f"), (99, b"b.xbt")]
WHERE = [(10, 400, 5), (11, 404, 5), (12, 2**33, 50), (13, 1, 5), (14, 2, 2**30 - 1, 9, 1), (15, 2**33 + 1, 50), (16, 400, 6)]
for functor in ("NfoLessThanSeekPos", "NfoGreaterThanSize", "NfoLessThanExt"):
    case(f"??R{functor}@@QEBA_NAEBUCNfoItem@CNomadArchive@@0@Z", "bool",
         [(lambda w, a=a, b=b: [w.alloc(struct.pack("<Q", archive(w, WHERE))), *(
             w.alloc(struct.pack("<QQQ", w.string(n), c, 0)) for c, n in (a, b))]) for a in SORTED for b in SORTED])
