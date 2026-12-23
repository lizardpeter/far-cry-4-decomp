"""code/core/file/filemanager.cpp"""
import random
import struct

from filefixtures import (DEVICE, FILLED, LOCKS, PRINTF, archive, buffer_file, fat, file_manager, file_system, item, log, nomad_path,
                          path_id, stream_file, vtable)

rng = random.Random(3)
CASES = []
PATHS = [None, b"", b"a", b"\\", b"\\\\", b"\\\\Server\\Share//X", b"\\one", b"/one", b"a//b\\\\c/\\d", b"trailing\\", b"trailing//",
         b"C:\\Dir\\File.TXT", b"UPPER/lower", b"\xc9t\xe9[\\]^_`{|}~", b"@AZ[`az{", b"\\\\\\three", b"//net", b"x" * 40]
PATHS += [bytes(rng.choice(b"aZ/\\.") for _ in range(rng.randrange(1, 14))) for _ in range(150)]
SIZES = [-1, 0, 1, 5, 13, 40, 0x104, -2**31]


def case(name, ret, inputs, **more):
    more.setdefault("imports", PRINTF)
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def text(w, s):
    return 0 if s is None else w.cstr(s)


OUT = lambda w: w.alloc(b"\xEE" * 0x140)  # noqa: E731
case("?FormatPath@CFileManager@@QEBAXPEBDPEADH@Z", "void",
     [(lambda w, p=p, n=n: [0, text(w, p), OUT(w), n]) for p in PATHS for n in SIZES] + [lambda w: [0, w.cstr("a"), 0, 5]])
ROOTS = [None, b"", b"a", b"C:\\DIR", b"c:\\dir\\file.txt", b"c:\\dir\\file.txt2", b"\\\\", b"upper\\", b"UPPER/", b"\xe9"]
case("?MakeRelativePath@CFileManager@@QEBAPEBDPEBD0@Z", "ptr",
     [(lambda w, p=p, r=r: [0, text(w, p), text(w, r)]) for p in PATHS[1:20] for r in ROOTS])


def world(w, archives=(), callback=0, data=b"D:\\game\\data_win32\\"):
    file_system(w)
    nomad_path(w, data)
    return file_manager(w, archives, callback)


for name in ("MakeAbsoluteFromDataPath", "MakeAbsoluteFromGenericDataPath"):
    case(f"?{name}@CFileManager@@QEBAXPEBDPEADH@Z", "void",
         [(lambda w, p=p, n=n, d=d: [world(w, data=d), text(w, p), OUT(w), n]) for p in PATHS[:30] for n in SIZES[:7]
          for d in (b"D:\\game\\data_win32\\", None)] + [lambda w: [world(w), w.cstr("a"), 0, 5]], fakes=DEVICE)
FILES = [b"graphics\\x.xbt", b"Graphics/Y.xbt", b"missing.xml", b"D:\\full\\path", b"\\\\net\\path", b"D:\\missing", b"", b"loose.xml"]
case("?FileGetTime@CFileManager@@UEBA_KPEBD@Z", "u64", [(lambda w, f=f: [world(w), w.cstr(f)]) for f in FILES], fakes=DEVICE)
case("?FileGetSize@CFileManager@@QEAA_KPEBD@Z", "u64", [(lambda w, f=f: [world(w), w.cstr(f)]) for f in FILES], fakes=DEVICE)

# --- with archives
IN_ARCHIVE = [(path_id(b"graphics\\x.xbt"), 4, 11, 0, 0), (path_id(b"graphics\\y.xbt"), 8, 11, 0, 0), (0x55, 2, 3, 77, 1)]
SUB = [(1, [(path_id(b"loose.xml"), 12, 3)])]
NAMES = [b"patch.dat", b"Common.DAT", None]


def three(w, priorities=(1, 3, 3)):
    """The first has part of the index loaded apart, the second everything, the third nothing."""
    kinds = [dict(entries=IN_ARCHIVE[1:2], sub=SUB), dict(entries=IN_ARCHIVE), dict()]
    return [(p, archive(w, name=n, dat=buffer_file(w, bytes(range(40))), **k)) for p, n, k in zip(priorities, NAMES, kinds)]


def loaded(w, count, **k):
    return world(w, three(w)[:count], **k)


KEYS = [e[0] for e in IN_ARCHIVE] + [SUB[0][1][0][0], 0x56]
case("?FileExists@CFileManager@@UEAA_NPEBD@Z", "bool",
     [(lambda w, f=f, n=n: [loaded(w, n), w.cstr(f)]) for f in FILES + [b"y" * 0x104, b"y" * 0x105] for n in range(4)],
     fakes=DEVICE, observe=LOCKS)
case("?GetArchive@CFileManager@@AEAAPEAVCNomadArchive@@PEBD@Z", "ptr",
     [(lambda w, f=f, n=n: [loaded(w, n), w.cstr(f)]) for f in (b"patch.dat", b"PATCH.dat", b"common.dat", b"", b"other") for n in range(4)],
     observe=LOCKS)
case("?FindArchiveAndFatInfo@CFileManager@@QEBA_NAEBVCPathID@@AEAPEBVCNomadArchive@@AEAVCFatItemSizeAndSeek@3@@Z", "bool",
     [(lambda w, k=k, n=n: [loaded(w, n), w.alloc(struct.pack("<Q", k)), w.alloc(b"\xEE" * 8), w.alloc(b"\xEE" * 12)])
      for k in KEYS for n in range(4)], observe=LOCKS)
V = "V?$ndVector@PEAVCNomadArchive@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
case(f"?GetArchiveVector@CFileManager@@AEBAXAEA{V}@Z", "void",
     [(lambda w, n=n, have=have, room=room: [world(w, [(i, 0x100 + i) for i in range(n)]),
                                             w.alloc(w.vector([b"\7" * 8] * have, have + room))])
      for n in (0, 1, 2, 9, 40) for have in (0, 3) for room in (0, 1, 50)])
case("?ArchiveAdd@CFileManager@@QEAAPEAVCNomadArchive@@PEAV2@H@Z", "ptr",
     [(lambda w, n=n, p=p, step=step, room=room: (lambda fm: (w.u32(fm + 0x1C, (n + room) << 6), [fm, 0x9999, p])[1])(
         world(w, [(i * step, 0x100 + i) for i in range(n)])))
      for n in (0, 1, 4, 33, 40) for p in (-1, 0, 1, 3, 100) for step in (0, 1) for room in (0, 1) if n or not room],
     fakes=FILLED, observe=LOCKS)


def closing(which):
    def setup(w):
        archives = three(w)
        fm = world(w, archives)
        return [fm, 0 if which is None else archive(w, name=b"other") if which == 3 else archives[which][1]]
    return setup


case("?ArchiveClose@CFileManager@@QEAAXPEAVCNomadArchive@@@Z", "void", [closing(i) for i in (0, 1, 2, 3, None)],
     observe=LOCKS)
case("?FileClose@CFileManager@@UEAAXPEAVIFile@@@Z", "void",
     [lambda w: [0, 0], lambda w: [0, buffer_file(w, b"abc")], lambda w: [0, stream_file(w, b"abc")]])
EXTENSIONS = "?ms_instance@CExtensionConfig@@1PEAV1@EA"


def renaming(w):
    """An archive's x.xbt, asked for when .xbt is a source extension: found only without the extension's replacement."""
    row = (struct.pack("<QQ", 1, 0) + w.vector([struct.pack("<Q", w.string(".xbt"))]) + struct.pack("<Q", w.string(".new"))
           + bytes(16))
    w.u64(w.va(EXTENSIONS), w.alloc(struct.pack("<QQII", 0, w.alloc(row), 1, 1 << 6)))
    return loaded(w, 3)


RAW = {"?LZO_DecompressInPlace@@YA_NPEAXK0K@Z": lambda r: 1}
case("?FileOpen@CFileManager@@QEAAPEAVIFile@@AEBVCPathID@@_N1@Z", "ptr",
     [(lambda w, k=k, n=n, m=m, raw=raw: [loaded(w, n), w.alloc(struct.pack("<Q", k)), m, raw])
      for k in KEYS for n in range(4) for m in (0, 1) for raw in (0, 1)], fakes=RAW, observe=LOCKS)
ACCESS = [1, 2, 4, 3, 5, 8, 0x21, 0x22, 0x24, 0x26, 0x40, 0x42, 0x60, 0x80, 0x81, 0x82, 0x84, 0xA1, 0xC0, 0x2001, 0x2021, 0x4001,
          0x4021, 0x400, 0x20]


def callback(w):
    """An object whose second virtual function is a case-by-case answer."""
    return w.alloc(struct.pack("<Q", w.alloc(struct.pack("<QQ", 0, w.va(ANSWER)))))


ANSWER = "?DoDeleteFile@CNativeFileSystem@@UEAA_NPEBD@Z"


def answer(r):
    log(r, "callback", r.cstr(1), r.arg(2) & 0xFFFFFFFF)
    return r.arg(2) & 1


case("?FileOpen@CFileManager@@UEAAPEAVIFile@@PEBDH_N@Z", "ptr",
     [(lambda w, f=f, a=a, raw=raw, n=n, cb=cb: [loaded(w, n, callback=callback(w) if cb else 0), w.cstr(f), a, raw])
      for f in FILES[:1] + FILES[2:4] + FILES[5:] for a in ACCESS for raw, n, cb in ((0, 0, 0), (0, 3, 0), (1, 3, 0), (0, 2, 1))]
     + [(lambda w, a=a: [renaming(w), w.cstr(FILES[0]), a, 0]) for a in (1, 0x4001, 0x8001)],
     fakes={**DEVICE, ANSWER: answer, **RAW}, observe=LOCKS)
case("?FileOpenHandle@CFileManager@@QEAAPEAVCPhysicalFile@@AEBVCPathID@@@Z", "ptr",
     [(lambda w, k=k, n=n, d=d: [loaded(w, n, data=d), w.alloc(struct.pack("<Q", k))])
      for k in KEYS for n in range(4) for d in (b"D:\\game\\data_win32\\", None)], fakes=DEVICE)


# --- opening an archive: its files are found by the file manager itself
FAT = fat(item(7) + item(9), free=[(5, 5), (3, 3)])


def adding(r):  # it has its own case
    log(r, "ArchiveAdd", r.arg(0), r.arg(1), r.i32(2))
    return r.arg(1)


def opening(access, name=b"worlds\\Common.dat", add=1, reopen=0, have=("fat", "dat"), others=2):
    def setup(w):
        first = three(w)[:others]
        files = [(path_id(name.lower()[:-3] + e.encode()), at, n, 0, 0) for e, at, n in (("fat", 0, len(FAT)), ("dat", 0, 9)) if e in have]
        fm = world(w, first + [(50, archive(w, files, name=b"holder", dat=buffer_file(w, FAT)))])
        old = archive(w, name=b"old", nfo_file=0) if reopen else 0
        return [fm, w.cstr(name), access, add, old, 2, 1]
    return setup


case("?ArchiveOpen@CFileManager@@QEAAPEAVCNomadArchive@@PEBDH_NPEAV2@H1@Z", "ptr",
     [opening(a, add=add, reopen=re, have=h) for a in (1, 2, 4, 0x41, 0x80) for add in (0, 1) for re in (0, 1)
      for h in (("fat", "dat"), ("fat",), ("dat",), ())]
     + [opening(1, n) for n in (b"patch.dat", b"COMMON.dat", b"missing", b"")]
     + [opening(a, b"missing.dat", have=("fat",)) for a in (1, 0x41)],
     fakes={**DEVICE, "?ArchiveAdd@CFileManager@@QEAAPEAVCNomadArchive@@PEAV2@H@Z": adding}, observe=LOCKS)
del vtable
