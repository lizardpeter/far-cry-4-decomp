"""code/core/file/file.cpp and file.h"""
import random
import struct
import zlib

from filefixtures import (CRT_HEAP, DEVICE, REALLOC, buffer_file, compressed, file_manager, file_system, lzo, physical,
                          stream_file, vtable)

rng = random.Random(7)
TEXT = bytes(rng.randrange(256) for _ in range(300))
SEEKS = [(d, m) for d in (0, 1, 5, 40, 100, 299, 300, 301, -1, -5, -400, 2**40) for m in (0, 1, 2, 3)]
M = "W4ESeekMoveMode@IFileSystem@@@Z"
CASES = []


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def with_buffer(make, size, *rest):
    """[file, buffer, size]"""
    return lambda w: [make(w), w.alloc(b"\xEE" * 400), size, *rest]


def io(cls, makers, sizes, write=True, **more):
    case(f"?Read@{cls}@@UEAAKPEAXK@Z", "u32", [with_buffer(m, n) for m in makers for n in sizes], **more)
    if write:
        case(f"?Write@{cls}@@UEAAKPEBXK@Z", "u32",
             [(lambda w, m=m, n=n: [m(w), w.alloc(TEXT), n]) for m in makers for n in sizes], **more)


def seek(cls, makers, seeks=SEEKS, **more):
    case(f"?Seek@{cls}@@UEAA_J_J{M}", "u64", [(lambda w, m=m, s=s: [m(w), *s]) for m in makers for s in seeks], **more)


def call(name, ret, makers, *rest, **more):
    case(name, ret, [(lambda w, m=m: [m(w), *rest]) for m in makers], **more)


# --- IFile
def strings(length, stored, extra=0):
    data = struct.pack("<I", length) + TEXT.replace(b"\0", b"x")[:stored]
    return lambda w, n: [buffer_file(w, data), w.alloc(struct.pack("<Q", w.string("old"))), n]


case("?ReadString@IFile@@QEAA_NAEAV?$ndStringBase@D@@K@Z", "bool",
     [(lambda w, s=s, n=n: s(w, n)) for s, sizes in (
         (strings(20, 20), (20, 21, 64, 300)), (strings(20, 19), (20, 64)), (strings(0, 5), (0, 1, 3, 4, 64)),
         (strings(3, 10), (0, 1, 2, 3, 4)), (lambda w, n: [buffer_file(w, b"\1\0\0"), w.alloc(8), n], (16,)))
      for n in sizes])
FILES = [lambda w, o=o: buffer_file(w, TEXT[:100], o) for o in (0, 10, 100)]
case("?ReadAt@IFile@@UEAAK_KPEAXK@Z", "u32",
     [(lambda w, m=m, o=o, n=n: [m(w), o, w.alloc(200), n]) for m in FILES for o in (0, 7, 99, 200) for n in (0, 9, 150)])
case("?WriteAt@IFile@@UEAAK_KPEBXK@Z", "u32",
     [(lambda w, m=m, o=o, n=n: [m(w), o, w.alloc(TEXT[100:]), n]) for m in FILES for o in (0, 7, 99) for n in (0, 9, 150)])
call("?GetCurrentPosition@IFile@@UEAA_JXZ", "u64", FILES)
call("?Prefetch@IFile@@UEAAX_KH@Z", "void", FILES, 1, 2)

# --- CPhysicalFile
PHYSICAL = [lambda w, h=h, p=p, s=s: physical(w, h, p, s)
            for h in (5, 6, 7) for p, s in ((0, 2**64 - 1), (50, 60), (100, 100), (2**64 - 1, 5))]
case("??0CPhysicalFile@@QEAA@H_NPEAVIFileSystem@@@Z", "ptr",
     [(lambda w, h=h, r=r, own=own: (file_system(w), [w.alloc(b"\xCD" * 0x30), h, r, 0x4321 if own else 0])[1])
      for h in (0, 5, -1) for r in (0, 1) for own in (0, 1)])
io("CPhysicalFile", PHYSICAL, (0, 1, 30, 300), fakes=DEVICE)
case("?ReadAt@CPhysicalFile@@UEAAK_KPEAXK@Z", "u32",
     [(lambda w, m=m, o=o, n=n: [m(w), o, w.alloc(400), n]) for m in PHYSICAL for o in (0, 50, 77, 2**64 - 1)
      for n in (0, 33)], fakes=DEVICE)
case("?WriteAt@CPhysicalFile@@UEAAK_KPEBXK@Z", "u32",
     [(lambda w, m=m, o=o, n=n: [m(w), o, w.alloc(TEXT), n]) for m in PHYSICAL for o in (0, 50, 77, 2**64 - 1)
      for n in (0, 33)], fakes=DEVICE)
seek("CPhysicalFile", PHYSICAL, SEEKS + [(50, 0), (50, 2), (10, 1), (4950, 1)], fakes=DEVICE)
call("?GetSize@CPhysicalFile@@UEAA_KXZ", "u64", PHYSICAL, fakes=DEVICE)
call("?SetEndOfFile@CPhysicalFile@@UEAA_NXZ", "bool", PHYSICAL, fakes=DEVICE)
PREFETCH = "?PrefetchContent@IFileSystem@@UEAAXH_K0@Z"


def prefetching(w, size):
    """The native file system's PrefetchContent is every empty function at once: give it one of its own to observe."""
    fs = file_system(w)
    table = w.alloc(w.read(vtable(w, "CNativeFileSystem"), 0x1B8))
    w.u64(table + 0x1A8, w.va("?DoDeleteFile@CNativeFileSystem@@UEAA_NPEBD@Z"))
    f = physical(w, 9)
    w.u64(fs, table)
    w.u64(w.va("?ms_mainInstance@IFileSystem@@0PEAV1@EA"), fs)
    return [f, 0x123456789, size]


def device_prefetch(r):
    r.m.calls.append(("PrefetchContent", r.i32(1), r.arg(2), r.arg(3)))
    return 0


case("?Prefetch@CPhysicalFile@@UEAAX_KH@Z", "void", [(lambda w, n=n: prefetching(w, n)) for n in (0, 77, -1)],
     fakes={"?DoDeleteFile@CNativeFileSystem@@UEAA_NPEBD@Z": device_prefetch})


def deleting(cls, makers, flags=(0, 1), **more):
    case(f"??_G{cls}@@UEAAPEAXI@Z", "ptr", [(lambda w, m=m, f=f: [m(w), f]) for m in makers for f in flags], **more)


deleting("CPhysicalFile", PHYSICAL[:2], fakes=DEVICE)


# --- CMemoryStreamFile, CMemoryFile
STREAMS = [lambda w, n=n, o=o, c=c: stream_file(w, TEXT[:n], o, c)
           for n, o, c in ((0, 0, None), (100, 0, None), (100, 40, 128), (100, 100, 100), (100, 100, 256), (0, 30, 512),
                           (100, 130, None), (3, 1, 16))]
case("??0CMemoryStreamFile@@QEAA@XZ", "ptr", [lambda w: [w.alloc(b"\xCD" * 0x20)]])
call("??1CMemoryStreamFile@@UEAA@XZ", "void", STREAMS)
deleting("CMemoryStreamFile", STREAMS[:3])
deleting("CDecompressedArchiveFile", [lambda w: stream_file(w, TEXT[:50], 0, None, "CDecompressedArchiveFile")])
call("?Reset@CMemoryStreamFile@@QEAAXXZ", "void", STREAMS)
io("CMemoryStreamFile", STREAMS, (0, 1, 10, 60, 61, 100, 156, 157, 300))
seek("CMemoryStreamFile", STREAMS)
call("?GetSize@CMemoryStreamFile@@UEAA_KXZ", "u64", STREAMS)


def memory_file(n, offset, capacity, access, target=b"\x55" * 80):
    def make(w):
        file_manager(w)
        under = 0 if target is None else buffer_file(w, target, 7, capacity=400)
        return stream_file(w, TEXT[:n], offset, capacity, "CMemoryFile", struct.pack("<QII", under, access, 0))
    return make


MEMORY = [memory_file(n, o, c, a) for n, o, c in ((0, 0, None), (100, 30, None), (100, 100, 180), (80, 90, None))
          for a in (1, 2, 3, 4, 6)] + [memory_file(50, 5, None, 1, None)]
case("??0CMemoryFile@@QEAA@PEAVIFile@@W4EOpenAccess@IFileSystem@@@Z", "ptr",
     [(lambda w, n=n, a=a: (file_manager(w), [w.alloc(b"\xCD" * 0x30), buffer_file(w, TEXT[:n]), a])[1])
      for n in (0, 1, 200) for a in (0, 1, 2, 3, 4, 5, 6, 8)])
def over_physical(size):
    def make(w):
        file_manager(w)
        return stream_file(w, TEXT[:100], 0, None, "CMemoryFile", struct.pack("<QII", physical(w, 5, 0, size), 2, 0))
    return make


call("??1CMemoryFile@@UEAA@XZ", "void", MEMORY + [over_physical(n) for n in (99, 100, 101)], fakes=DEVICE)
deleting("CMemoryFile", MEMORY[:4])
io("CMemoryFile", MEMORY, (0, 1, 60, 70, 71, 200))
call("?SetEndOfFile@CMemoryFile@@UEAA_NXZ", "bool", MEMORY)


# --- CSequentialWriter
def writer(used, size, pointer=500, fast=1):
    def make(w):
        buf = w.alloc((TEXT[::-1])[:used] + bytes(size - used))
        return w.alloc(struct.pack("<QB7xQQIIQ", vtable(w, "CSequentialWriter"), fast, buffer_file(w, TEXT[:60], 20, capacity=700),
                                   pointer, used, size, buf))
    return make


WRITERS = [writer(u, s, f * 500, f) for u, s in ((0, 64), (10, 64), (64, 64), (30, 200)) for f in (0, 1)]
case("??0CSequentialWriter@@QEAA@PEAVIFile@@K@Z", "ptr",
     [(lambda w, n=n: [w.alloc(b"\xCD" * 0x30), buffer_file(w, TEXT[:77]), n]) for n in (0, 1, 4096)])
call("??1CSequentialWriter@@UEAA@XZ", "void", WRITERS)
deleting("CSequentialWriter", WRITERS[:3])
io("CSequentialWriter", WRITERS, (0, 1, 34, 54, 55, 64, 65, 170, 171, 300))
seek("CSequentialWriter", WRITERS)
call("?SetEndOfFile@CSequentialWriter@@UEAA_NXZ", "bool", WRITERS)
call("?GetSize@CSequentialWriter@@UEAA_KXZ", "u64", WRITERS)


# --- CMemoryBufferFile
def buffers(w, k):
    n, o, a, c, own, grow = k
    return buffer_file(w, TEXT[:n], o, a, c, own, grow)


BUFFERS = [lambda w, k=k: buffers(w, k)
           for k in [(n, o, a, c, own, 64) for n, o, c in ((0, 0, 0), (0, 0, 50), (100, 0, 100), (100, 70, 100), (100, 100, 120))
                     for a in (0, 1, 2, 3) for own in (0, 1, 2)] + [(20, 10, 3, 20, 2, 5000), (20, 10, 3, 20, 2, 7)]]
case("??0CMemoryBufferFile@@QEAA@PEBX_KW4EAccessMode@0@W4EOwnershipMode@0@@Z", "ptr",
     [[b"\xCD" * 0x38, 0x12345678, 0x1000 + a, a, o] for a in (1, 2, 3) for o in (0, 1)])
call("??1CMemoryBufferFile@@UEAA@XZ", "void", BUFFERS)
deleting("CMemoryBufferFile", BUFFERS[12:15])
io("CMemoryBufferFile", BUFFERS, (0, 1, 30, 31, 50, 51, 100, 120), fakes=REALLOC)
CASES[-1]["inputs"] += [(lambda w, m=m: [m(w), 0, 5]) for m in BUFFERS]  # no data
seek("CMemoryBufferFile", BUFFERS[24:])
call("?GetSize@CMemoryBufferFile@@UEAA_KXZ", "u64", BUFFERS)


# --- CArchiveFile, CFileFragment
def archive_file(offset, start, end):
    def make(w):
        archive = w.alloc(b"\0" * 0x40 + struct.pack("<Q", buffer_file(w, TEXT)) + bytes(0xC0))
        return w.alloc(struct.pack("<QQQQQII", vtable(w, "CArchiveFile"), offset, start, end, archive, 9, 1))
    return make


def fragment(offset, start, end, owner=0, cls="CFileFragment"):
    def make(w):
        f = buffer_file(w, TEXT)
        return w.alloc(struct.pack("<QQB7xQQQQ", vtable(w, cls), f, owner, offset, start, end, f))
    return make


RANGES = [(0, 0, 300), (50, 50, 120), (90, 50, 120), (120, 50, 120), (10, 10, 10), (260, 250, 400)]
ARCHIVED, FRAGMENTS = [archive_file(*r) for r in RANGES], [fragment(*r) for r in RANGES]
for cls, makers in (("CArchiveFile", ARCHIVED), ("CFileFragment", FRAGMENTS)):
    io(cls, makers, (0, 1, 30, 31, 70, 71, 300))
    seek(cls, makers)
    call(f"?GetSize@{cls}@@UEAA_KXZ", "u64", makers)
case("?Prefetch@CArchiveFile@@UEAAX_KH@Z", "void",
     [lambda w: (file_system(w), [prefetched_archive(w), 0x222222222, 33])[1]],
     fakes={"?DoDeleteFile@CNativeFileSystem@@UEAA_NPEBD@Z": device_prefetch})
deleting("CArchiveFile", ARCHIVED[:1])
case("??0CFileFragment@@QEAA@PEAVIFile@@_N_K2@Z", "ptr", [[b"\xCD" * 0x30, 0x1234, o, 2**33, 2**34] for o in (0, 1)])
case("??0CMemoryBufferFileFragment@@QEAA@PEAVCMemoryBufferFile@@_K1@Z", "ptr", [[b"\xCD" * 0x38, 0x1234, 2**33, 2**34]])
call("?GetData@CMemoryBufferFileFragment@@QEAAPEBDXZ", "ptr",
     [fragment(*r, cls="CMemoryBufferFileFragment") for r in RANGES]
     + [lambda w: w.alloc(0x38)])
for cls in ("CFileFragment", "CMemoryBufferFileFragment"):
    deleting(cls, [fragment(0, 0, 9, o, cls) for o in (0, 1)]
             + [lambda w, c=cls: w.alloc(struct.pack("<QQB", vtable(w, c), 0, 1) + bytes(0x30))])


def prefetched_archive(w):
    f, offset, size = prefetching(w, 5)
    archive = w.alloc(b"\0" * 0x40 + struct.pack("<Q", f) + bytes(0xC0))
    return w.alloc(struct.pack("<QQQQQII", vtable(w, "CArchiveFile"), 0, 100, 200, archive, 9, 1))


def prefetched(cls, at):
    def setup(w):
        f, offset, size = prefetching(w, 5)
        return [w.alloc(struct.pack("<Q", vtable(w, cls)) + bytes(at - 8) + struct.pack("<Q", f) + bytes(0x60)), offset, 12]
    return setup


for cls, at in (("CSequentialWriter", 0x10), ("CFileFragment", 8), ("CCompressedFile", 8)):
    case(f"?Prefetch@{cls}@@UEAAX_KH@Z", "void", [prefetched(cls, at)],
         fakes={"?DoDeleteFile@CNativeFileSystem@@UEAA_NPEBD@Z": device_prefetch})
for cls in ("CSequentialWriter",):
    CASES[:] = [c for c in CASES if c["name"] != f"?Read@{cls}@@UEAAKPEAXK@Z"]
    call(f"?Read@{cls}@@UEAAKPEAXK@Z", "u32", WRITERS[:1], 0, 5)


# --- CCompressedFile
BLOCK = 128
PARTS = [bytes(rng.choice(b"abcd") for _ in range(BLOCK)) for _ in range(5)]
BLOCKS = [("z", PARTS[0]), ("l", PARTS[1]), ("z", PARTS[2]), ("l", PARTS[3]), ("z", PARTS[4][:50])]
GOOD = compressed(BLOCKS)
SOURCES = [GOOD, compressed([]), compressed(BLOCKS[:1]), compressed(BLOCKS, table=lambda t: t[::-1]),
           compressed([("l", PARTS[1]), (b"\x11\0\0", PARTS[2])]),  # the second one unpacks to nothing
           compressed([("l", PARTS[1])], table=lambda t: [t[0], (t[1][0] - 1, t[1][1])]),  # and this to too much
           compressed([("z", PARTS[0])] * 2, table=lambda t: [t[0], (300, t[1][1]), (400, t[2][1])]),  # over a block
           compressed([("z", PARTS[0])] * 2, table=lambda t: [t[0], t[1], (t[2][0], t[2][1] + 500)]),
           compressed([("z", PARTS[0])] * 2, table=lambda t: [t[0], t[1], (t[2][0], t[2][1] + 20)]),  # past the file's end
           compressed(BLOCKS, table=lambda t: t[1:]),  # nothing covers the start
           compressed([(lzo(PARTS[1])[:-1], PARTS[1])]),  # the right size, but cut short: an error
           GOOD[:-3]]


def table_of(data):
    at = struct.unpack_from("<I", data)[0]
    n = min(struct.unpack_from("<I", data, at)[0], (len(data) - at - 4) // 8)
    return sorted((struct.unpack_from("<II", data, at + 4 + 8 * i) for i in range(n)), key=lambda e: e[0])


def reader(data, offset=0, loaded=None, writing=0, used=0, table=None, prefix=b"", owner=0, room=0):
    """A CCompressedFile; loaded: (block index, its data, position in it)"""
    def make(w):
        entries = table_of(data) if table is None else table
        src = buffer_file(w, prefix + data, len(prefix), capacity=len(prefix) + len(data) + room)
        rows = [struct.pack("<II", *e) for e in entries]
        content = loaded[1] if loaded else (PARTS[0] * 2)[:used]
        buf = w.alloc(content + bytes(BLOCK - len(content)))
        end = BLOCK if writing else len(content)
        at = loaded[2] if loaded else used if writing else 0
        size = BLOCK * 11 // 10
        return w.alloc(struct.pack("<QQBxxxIB3xII4x", vtable(w, "CCompressedFile"), src, owner, len(prefix), writing,
                                   BLOCK, offset)
                       + w.vector(rows, len(rows) + 3) + struct.pack("<QQQi4xQI4x", buf, buf + at, buf + end,
                                                                 loaded[0] if loaded else -1, w.alloc(size), size))
    return make


ZL = {"imports": CRT_HEAP}
STATES = ([reader(s, o) for s in SOURCES[:-1] for o in (0, 1, 127, 128, 300, 511, 512, 561, 562, 700)]
          + [reader(GOOD, 128 + p, (1, PARTS[1], p)) for p in (0, 60, 128)]
          + [reader(GOOD, 40, prefix=b"head" * 5), reader(GOOD, 10, (0, PARTS[0], 10))])
case("??0CCompressedFile@@QEAA@PEAVIFile@@_N1K@Z", "ptr",
     [(lambda w, s=s, p=p, c=c, n=n: [w.alloc(b"\xCD" * 0x68), buffer_file(w, p + s, len(p)), c ^ 1, c, n])
      for s in SOURCES for p in (b"", b"12345") for c in (0, 1) for n in (128, 0x8000)]
     + [lambda w: [w.alloc(b"\xCD" * 0x68), buffer_file(w, struct.pack("<II", 4, 0x4000) + bytes(64)), 0, 0, 128]])
case("?ReadBlockTable@CCompressedFile@@AEAAXXZ", "void",
     [(lambda w, n=n, k=k: [w.alloc(struct.pack("<QQ", vtable(w, "CCompressedFile"), buffer_file(w, struct.pack("<I", n) + b"".join(
         struct.pack("<II", rng2.randrange(9999), i) for rng2 in [random.Random(n)] for i in range(k)))) + bytes(0x58))])
      for n, k in ((0, 0), (1, 1), (20, 20), (90, 90), (20, 19), (0x3FFF, 5), (0x4000, 5), (2**32 - 1, 5))])
case("?FindBlockFromUncompOffset@CCompressedFile@@AEAAHK@Z", "u32",
     [(lambda w, s=s, o=o: [reader(s)(w), o]) for s in SOURCES[:-1] for o in (0, 1, 127, 128, 129, 300, 561, 562, 563, 2**32 - 1)])
call("?ReadCurrentBlock@CCompressedFile@@AEAA_NXZ", "bool", STATES, **ZL)
case("?Read@CCompressedFile@@UEAAKPEAXK@Z", "u32",
     [(lambda w, m=m, n=n: [m(w), w.alloc(1000), n]) for m in STATES for n in (0, 1, 128, 700)], **ZL)
seek("CCompressedFile", STATES + [reader(SOURCES[6], 5, (0, PARTS[0], 5)),reader(GOOD, 40, writing=1, used=40)],
     [(d, m) for d in (0, 1, 60, 128, 200, 561, 562, 600, -1, -128) for m in (0, 1, 2, 3)])
WRITING = [reader(b"\0\0\0\0", 0, writing=1, used=u, table=t, owner=o, room=r, prefix=p)
           for u, t in ((0, []), (1, []), (60, [(0, 0x80000004)]), (128, [(0, 0x80000004), (128, 0x80000030)]))
           for o, r, p in ((0, 900, b""), (1, 900, b"xy"), (0, 10, b""))]
OFFSETS = [lambda w, m=m: (lambda f: (w.u32(f + 0x20, 1000), f)[1])(m(w)) for m in WRITING]
call("?WriteCurrentBlock@CCompressedFile@@AEAA_NXZ", "bool", OFFSETS, **ZL)
case("?Write@CCompressedFile@@UEAAKPEBXK@Z", "u32",
     [(lambda w, m=m, n=n: [m(w), w.alloc(TEXT * 2), n]) for m in OFFSETS for n in (0, 1, 68, 128, 129, 400)], **ZL)
call("??1CCompressedFile@@UEAA@XZ", "void", OFFSETS + STATES[:2] + [reader(GOOD, owner=1)], **ZL)
deleting("CCompressedFile", OFFSETS[:4], **ZL)
call("?GetSize@CCompressedFile@@UEAA_KXZ", "u64", STATES + OFFSETS)

# --- the types
ID = "UEBAPEBUSHierarchyInfo@CDynamicType@@XZ"
CLASSES = ["CPhysicalFile", "CSequentialWriter", "CMemoryStreamFile", "CMemoryFile", "CMemoryBufferFile", "CArchiveFile",
           "CFileFragment", "CMemoryBufferFileFragment", "CCompressedFile", "CDecompressedArchiveFile"]
for cls in CLASSES:
    case(f"?GetHierarchyInfo@{cls}@@{ID}", "ptr", [lambda w, c=cls: [w.alloc(struct.pack("<Q", vtable(w, c)))]])
for cls in ("CMemoryFile", "CMemoryBufferFileFragment", "CDecompressedArchiveFile"):
    case(f"?GetClassHierarchyInfo@{cls}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ", "ptr", [[]])


def hierarchy_inputs(cls, member=False):
    """The two roots and IFile's direct subclasses each have a 24-byte local static."""
    chain = [cls] if cls in ("IFile", "CFileManager") else ["IFile", cls]

    def setup(w, initialized):
        ids = []
        for i, name in enumerate(chain):
            getter = f"?GetClassHierarchyInfo@{name}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ"
            info = w.va(f"?sm_HierarchyInfo@?1?{getter}@4U?$SHierarchyInfoDecl@$0{i}@4@A")
            ids.append(zlib.crc32(name.encode()))
            if i < initialized:
                data = struct.pack("<QI4x" + "I" * len(ids), w.cstr(name), len(ids), *ids)
                w.write(info, data.ljust(24, b"\0"))
            else:
                w.write(info, bytes(24))
        return [w.alloc(struct.pack("<Q", vtable(w, cls)))] if member else []

    # Nothing cached, just the parent cached (when derived), or the entire chain cached.
    return [lambda w, n=n: setup(w, n) for n in range(len(chain) + 1)]


# Count calls to SetContent, including a redundant initialization that writes the same ID again.
TYPE_ID = {"?SetContent@CStringID@@AEAAXPEBD_N1@Z": 0}
for cls in ("IFile", "CPhysicalFile", "CSequentialWriter", "CMemoryStreamFile", "CMemoryBufferFile", "CArchiveFile",
            "CFileFragment", "CCompressedFile", "CFileManager"):
    case(f"?GetClassHierarchyInfo@{cls}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ", "ptr", hierarchy_inputs(cls), observe=TYPE_ID)
case(f"?GetHierarchyInfo@CFileManager@@{ID}", "ptr", hierarchy_inputs("CFileManager", member=True), observe=TYPE_ID)
case("??$DynamicCast@VCMemoryStreamFile@@@@YAPEAVCMemoryStreamFile@@PEAVCDynamicType@@@Z", "ptr",
     [[0]] + [(lambda w, c=c: [w.alloc(struct.pack("<Q", vtable(w, c)))]) for c in CLASSES + ["CFileManager"]])
for cls in ("CArchiveFile", "CCompressedFile", "CDecompressedArchiveFile", "CFileFragment", "CMemoryBufferFile", "CMemoryStreamFile"):
    call(f"?SetEndOfFile@{cls}@@UEAA_NXZ", "bool", [lambda w: w.alloc(0x40)])
call("?Write@CDecompressedArchiveFile@@UEAAKPEBXK@Z", "u32", [lambda w: w.alloc(0x40)], 0, 5)
