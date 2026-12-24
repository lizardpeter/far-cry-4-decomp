"""code/platforms/windows/core/file: filesystem_native.cpp and path_native.cpp; code/core/file: ifilesystem.cpp and path.cpp.
The device is fake, by the names it is asked for: `missing` isn't there, `dir` is a directory, `ro` is read-only, handle 6
fails."""
import fnmatch
import random
import struct

from filefixtures import FILLED, MAIN_FS, NOMAD_PATH, PRINTF, log, vtable

rng = random.Random(9)
CASES = []
PATHS = [b"", b"a", b"\\", b"\\\\", b"\\\\Server\\Share//X", b"\\one", b"/one", b"a//b\\\\c/\\d", b"trail\\", b"trail//", b"C:\\Dir\\File.TXT",
         b".\\here", b"..", b"UP/lower", b"\xc9t\xe9[_]", b"\\\\\\three", b"//net", b"x:", b"bin", b"C:\\Game\\bin\\", b"C:\\bin\\bin\\x\\",
         b"C:\\cabinet\\y", b"D:/fc4/bin/win", b"nobin/"]
PATHS += [bytes(rng.choice(b"aZ/\\.:") for _ in range(rng.randrange(1, 14))) for _ in range(120)]
TIMES = [0, 1, 0xFFFFFFFF, 0x1_0000_0000, 0x1D0_1234_5678_9ABC, 2**64 - 1]


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more, "imports": {**WIN, **PRINTF, **more.get("imports", {})}})


# --- Win32
def attributes(name):
    n = name.lower()
    return 0xFFFFFFFF if b"missing" in n else 0x10 if b"dir" in n else 0x21 if b"ro" in n else 0x20


def by_name(what, result, count=1):
    """An A function: its first argument is a name, the second may be one too."""
    def fake(r):
        names = [r.cstr(i) if i < count else r.arg(i) & 0xFFFFFFFF for i in range(max(count, 2))]
        log(r, what, *names[:count + (what == "SetFileAttributesA")])
        return result(names)
    return fake


def file_data(seed):
    return struct.pack("<9I", *((seed * (i + 3) * 0x9E3779B1) & 0xFFFFFFFF for i in range(9)))


def attributes_ex(r):
    name = r.cstr(0)
    log(r, "GetFileAttributesExA", name, r.arg(1) & 0xFFFFFFFF)
    if b"missing" in name:
        return 0
    r.write(r.arg(2), struct.pack("<I", attributes(name)) + file_data(len(name))[4:])
    return 1


def info_by_handle(r):
    log(r, "GetFileInformationByHandle", r.arg(0))
    if r.arg(0) == 6:
        return 0
    r.write(r.arg(1), struct.pack("<I", 0x10) + file_data(r.arg(0) & 0xFF)[4:28] + file_data(77)[:24])
    return 1


def create(r):
    log(r, "CreateFileA", r.cstr(0), *(r.arg(i) & 0xFFFFFFFF for i in range(1, 6)), r.arg(6), r.arg(3))
    return 2**64 - 1 if b"missing" in r.cstr(0) else 0x7000_0000 + len(r.cstr(0))


def transfer(what):
    def fake(r):
        log(r, what, *(r.arg(i) for i in (0, 1)), r.arg(2) & 0xFFFFFFFF, r.arg(4))
        r.write(r.arg(3), struct.pack("<I", (r.arg(2) & 0xFFFFFFFF) // 2))
        return int(r.arg(0) != 6)
    return fake


def times(r):
    log(r, "GetFileTime", r.arg(0))
    if r.arg(0) == 6:
        return 0
    for i in range(3):
        r.write(r.arg(1 + i), file_data(i + 5)[:8])
    return 1


def set_times(r):
    log(r, "SetFileTime", r.arg(0), *(bytes(r.read(r.arg(i), 8)) for i in (1, 2, 3)))
    return int(r.arg(0) not in (6, 0x7000_0003))


def seek(r):
    log(r, "SetFilePointerEx", r.arg(0), r.arg(1), r.arg(3) & 0xFFFFFFFF)
    if r.arg(0) == 6:
        return 0
    r.write(r.arg(2), struct.pack("<Q", (r.arg(1) + 0x1000 * (r.arg(3) & 3)) & 2**64 - 1))
    return 1


def size_ex(r):
    if r.arg(0) == 6:
        return 0
    r.write(r.arg(1), struct.pack("<Q", 0x1_2345_6789 * r.arg(0) & 2**64 - 1))
    return 1


def to_local(r):
    v = struct.unpack("<Q", r.read(r.arg(0), 8))[0]
    r.write(r.arg(1), struct.pack("<Q", (v * 3 + 1) & 2**64 - 1))
    return 1


def to_system(r):
    v = struct.unpack("<Q", r.read(r.arg(0), 8))[0]
    log(r, "FileTimeToSystemTime", v)
    if v == 1:
        return 0
    r.write(r.arg(1), struct.pack("<8H", *((v >> 5 * i) & 0xFFFF for i in range(8))))
    return 1


def simple(what, result):
    def fake(r):
        log(r, what, r.arg(0))
        return int(result(r.arg(0)))
    return fake


# A tree of names. A search is a block: which list, and how far.
TREE = {"c:\\game\\": [".", "..", "a.txt", "Sub", "B.TXT", "\u00c9t\u00e9.dat", ".hidden", "Sub.dir", "Empty"],
        "c:\\game\\sub\\": [".", "..", "Deep", "in.txt"], "c:\\game\\sub\\deep\\": [".", "ro.txt", "x.txt"],
        "c:\\game\\sub.dir\\": ["c.txt", "missing.txt"], "": ["loose.txt", "Sub"], "sub\\": ["deeper.txt"]}
DIRS = {"Sub", "Sub.dir", "Empty", "Deep", ".", ".."}
LISTS = list(TREE)


def found(r, block, out):
    which, at, matcher = struct.unpack("<III", r.read(block, 12))
    names = [n for n in TREE[LISTS[which]] if fnmatch.fnmatchcase(n.lower(), PATTERNS[matcher])]
    if at >= len(names):
        return 0
    r.write(block + 4, struct.pack("<I", at + 1))
    name = names[at].encode("utf-16-le") + b"\0\0"
    r.write(out, struct.pack("<I", 0x10 if names[at] in DIRS else 0x20) + file_data(at)[:36] + bytes(4) + name)
    return 1


PATTERNS = []


def find_first(r):
    path = r.m.wstr(r.arg(0))
    log(r, "FindFirstFileW", path)
    at = max(path.rfind(c) for c in "\\/:") + 1
    directory, pattern = path[:at].lower(), path[at:].lower()
    pattern = {"*.*": "*"}.get(pattern, pattern)
    if directory not in TREE:
        return 2**64 - 1
    if pattern not in PATTERNS:
        PATTERNS.append(pattern)
    block = r.alloc(16)
    r.write(block, struct.pack("<III", LISTS.index(directory), 0, PATTERNS.index(pattern)))
    return block if found(r, block, r.arg(1)) else 2**64 - 1


def wide(what, result):
    def fake(r):
        log(r, what, r.m.wstr(r.arg(0)))
        return int(result(r.m.wstr(r.arg(0))))
    return fake


def last_error(r):
    log(r, "GetLastError")
    return 0xB7


def format_message(r):
    log(r, "FormatMessageA", *(r.arg(i) & 0xFFFFFFFF for i in (0, 2, 3, 5)), r.arg(1), r.arg(6))
    text = b"It failed.\r\n\n"
    r.write(r.arg(4), text + b"\0")
    return len(text)


WIN = {
    "GetFileAttributesExA": attributes_ex, "GetFileInformationByHandle": info_by_handle, "CreateFileA": create,
    "ReadFile": transfer("ReadFile"), "WriteFile": transfer("WriteFile"), "GetFileTime": times, "SetFileTime": set_times,
    "SetFilePointerEx": seek, "GetFileSizeEx": size_ex, "FileTimeToLocalFileTime": to_local, "FileTimeToSystemTime": to_system,
    "CloseHandle": simple("CloseHandle", lambda h: h != 6), "SetEndOfFile": simple("SetEndOfFile", lambda h: h != 6),
    "FlushFileBuffers": simple("FlushFileBuffers", lambda h: h != 6),
    "SetLastError": simple("SetLastError", lambda h: 0), "GetLastError": last_error, "FormatMessageA": format_message,
    "GetFileAttributesA": by_name("GetFileAttributesA", lambda n: attributes(n[0])),
    "SetFileAttributesA": by_name("SetFileAttributesA", lambda n: int(b"missing" not in n[0])),
    "DeleteFileA": by_name("DeleteFileA", lambda n: int(b"missing" not in n[0])),
    "MoveFileA": by_name("MoveFileA", lambda n: int(b"missing" not in n[0]), 2),
    "DeleteFileW": wide("DeleteFileW", lambda n: "missing" not in n), "RemoveDirectoryW": wide("RemoveDirectoryW", lambda n: "deep" not in n),
    "FindFirstFileW": find_first, "FindNextFileW": lambda r: found(r, r.arg(0), r.arg(1)),
    "FindClose": lambda r: (log(r, "FindClose"), 1)[1],
}
FATAL = "?ms_fatalErrorFuncPointer@IFileSystem@@1V?$CSimpleCallback@$$A6AXPEBD_N1@Z@@A"
CALLBACK = 0x18005BB80  # CompareFileTime's address, for a function that is faked and that nothing here calls
SEEN = {CALLBACK: lambda r: log(r, "callback", r.arg(0), r.cstr(1), r.arg(2) & 0xFF, r.arg(3) & 0xFF)}


def native(w, callback=False, cls="CNativeFileSystem"):
    fs = w.alloc(struct.pack("<Q", vtable(w, cls)))
    w.u64(w.va(MAIN_FS), fs)
    if callback:
        w.write(w.va(FATAL), struct.pack("<QQ", 0x1234, CALLBACK))
    return fs


FS = "@CNativeFileSystem@@UEAA"
NAMES = [b"file.txt", b"missing", b"a dir", b"ro", b"\\x", b""]
HANDLES = [0, 5, 6, -1, -2**31, 2**31 - 1]


def named(name, ret, *rest, names=NAMES, **more):
    """A method taking a name, then `rest`: each a list of values or a buffer's bytes."""
    combos = [()]
    for values in rest:
        combos = [c + (v,) for c in combos for v in (values if isinstance(values, list) else [values])]
    case(name, ret, [(lambda w, n=n, c=c: [native(w), w.cstr(n), *(w.alloc(v) if isinstance(v, bytes) else v for v in c)])
                     for n in names for c in combos], **more)


def handled(name, ret, *rest, **more):
    combos = [()]
    for values in rest:
        combos = [c + (v,) for c in combos for v in (values if isinstance(values, list) else [values])]
    case(name, ret, [(lambda w, h=h, c=c: [native(w), h, *(w.alloc(v) if isinstance(v, bytes) else v for v in c)])
                     for h in HANDLES for c in combos], **more)


JUNK = b"\xCD" * 0x30
named(f"?GetFileInfo{FS}_NPEBDAEAUSFileInfo@IFileSystem@@@Z", "bool", JUNK)
named(f"?GetFileInfo{FS}_NPEBDAEAUSFullFileInfo@IFileSystem@@@Z", "bool", JUNK)
handled(f"?GetFileInfo{FS}_NHAEAUSFileInfo@IFileSystem@@@Z", "bool", JUNK)
handled(f"?GetFileInfo{FS}_NHAEAUSFullFileInfo@IFileSystem@@@Z", "bool", JUNK)
named(f"?GetFileTime{FS}_NPEBDAEA_K@Z", "bool", JUNK)
named(f"?GetFileTime{FS}_NPEBDAEA_K11@Z", "bool", JUNK, JUNK, JUNK)
handled(f"?GetFileTime{FS}_NHAEA_K@Z", "bool", JUNK)
handled(f"?GetFileTime{FS}_NHAEA_K00@Z", "bool", JUNK, JUNK, JUNK)
named(f"?SetFileTime{FS}_NPEBD_K11@Z", "bool", TIMES, [7, 2**40], [2**63 + 5], names=NAMES + [b"abc"])
handled(f"?SetFileTime{FS}_NH_K00@Z", "bool", TIMES, [7, 2**40], [2**63 + 5])
case(f"?ConvertFileTimeToSystemTime{FS}_N_KAEAG11111@Z", "bool",
     [(lambda w, t=t: [native(w), t, *(w.alloc(b"\xCD" * 8) for _ in range(6))]) for t in TIMES])
ACCESS = [1 << i for i in range(16)] + [0] + [rng.getrandbits(15) for _ in range(120)]
case(f"?OpenCreateFile{FS}HPEBDK@Z", "u32",
     [(lambda w, n=n, a=a, c=c: [native(w, c), w.cstr(n), a]) for a in ACCESS for n in (b"file.txt", b"missing") for c in (0, 1)],
     fakes=SEEN)
named(f"?OpenCreateFileForWrite{FS}HPEBD_K@Z", "u32", [0, 5, 2**33])
handled(f"?CloseFile{FS}XH@Z", "void")
handled(f"?ReadFile{FS}_NHPEAXKPEAK@Z", "bool", JUNK, [0, 9, 2**32 - 1], JUNK)
handled(f"?WriteFile{FS}_NHPEBXKPEAK@Z", "bool", JUNK, [0, 9, 2**32 - 1], JUNK)
copied = lambda r: (log(r, "CopyFileA", r.cstr(0), r.cstr(1), r.arg(2) & 0xFFFFFFFF), int(b"missing" not in r.cstr(0)))[1]  # noqa: E731
case(f"?DoCopyFile{FS}_NPEBD0_N@Z", "bool", [(lambda w, n=n, f=f: [native(w), w.cstr(n), w.cstr("to"), f]) for n in NAMES for f in (0, 1)],
     imports={"CopyFileA": copied})
handled(f"?SetFilePointer{FS}_JH_JW4ESeekMoveMode@IFileSystem@@@Z", "u64", [0, 7, -5, 2**40], [0, 1, 2])
handled(f"?SetEndOfFile{FS}_NH@Z", "bool")
handled(f"?FlushFile{FS}XH@Z", "void")
named(f"?FileExist{FS}_NPEBD@Z", "bool")
case(f"?CompareFileTime{FS}J_K0@Z", "u32", [[0, a, b] for a in TIMES for b in TIMES])
named(f"?GetFileSize{FS}_KPEBD@Z", "u64")
handled(f"?GetFileSize{FS}_KH@Z", "u64")
case(f"?MakeFullPath{FS}XPEADPEBD1@Z", "void",
     [(lambda w, p=p, r=r: [native(w), w.alloc(b"\xEE" * 80), w.cstr(p), w.cstr(r)]) for p in PATHS for r in (b"", b"D:\\Root\\")])
named(f"?DoDeleteFile{FS}_NPEBD@Z", "bool")
case(f"?Move{FS}_NPEBD0_N@Z", "bool", [(lambda w, a=a, b=b, o=o: [native(w), w.cstr(a), w.cstr(b), o])
                                       for a in NAMES for b in NAMES for o in (0, 1)])
SOME = [b"", b"name", b"c:\\dir\\x\\file.txt", b"rel/dir\\", b"missing\\a/b", b"missing\\", b"\\missing\\x", b"c:\\missing\\ok\\bad\\file",
        b"missing/fail/ok/", b"missing/fail\\"]
LAST_ERROR = 0x700068  # in the thread block


def make_directory(r):
    name = r.cstr(0)
    log(r, "CreateDirectoryA", name, r.arg(1))
    r.write(LAST_ERROR, struct.pack("<I", 0xB7 if b"there" in name[-6:] else 5))
    return 0 if b"bad" in name[-4:] or b"there" in name[-6:] else 2 if b"odd" in name[-4:] else 1


SOME += [b"c:\\missing\\there\\x", b"missing\\bad/there/", b"missing\\there\\bad/", b"missing\\odd\\", b"missing\\bad\\good\\x"]
case(f"?MakeSureDirectoryExist{FS}_NPEBD@Z", "bool", [(lambda w, n=n: [native(w), w.cstr(n)]) for n in SOME],
     imports={"CreateDirectoryA": make_directory, "GetLastError": lambda r: struct.unpack("<I", r.read(LAST_ERROR, 4))[0]})
case(f"?ConvertPath{FS}XPEBDPEAD@Z", "void", [(lambda w, p=p: [native(w), w.cstr(p), w.alloc(b"\xEE" * 60)]) for p in PATHS])
case(f"?MakePathValid{FS}XPEADPEBD@Z", "void", [(lambda w, p=p: [native(w), w.alloc(b"\xEE" * 60), w.cstr(p)]) for p in PATHS[:20]])
named(f"?SetFileAttributesA{FS}_NPEBDK@Z", "bool", [0, 0x80, 2**32 - 1])
named(f"?GetFileAttributesA{FS}_NPEBDAEAK@Z", "bool", JUNK)
case(f"?ReadError{FS}XH@Z", "void", [(lambda w, c=c: [native(w, c), 4]) for c in (0, 1)], fakes=SEEN,
     imports={"sprintf": lambda r: log(r, r.cstr(1), r.arg(2) & 0xFFFFFFFF)})
case(f"?HandleDamageDisk{FS}XPEBD_N@Z", "void",
     [(lambda w, c=c, d=d: [native(w, c), w.cstr("a file"), d]) for c in (0, 1) for d in (0, 1)], fakes=SEEN)

# --- visitors
VEC = "V?$ndVector@V?$ndStringBase@D@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
case("??0CCounterFileSystemVisitor@@QEAA@I@Z", "ptr", [(lambda w, n=n: [w.alloc(b"\xCD" * 16), n]) for n in (0, 5, 2**32 - 1)])
case(f"??0CVectorFileSystemVisitor@@QEAA@AEA{VEC}_NI1@Z", "ptr",
     [(lambda w, n=n, a=a, b=b: [w.alloc(b"\xCD" * 32), 0x4444, a, n, b]) for n in (0, 2**32 - 1) for a in (0, 1) for b in (0, 1)])


def counter(w, maximum=0, count=0):
    return w.alloc(struct.pack("<QII", vtable(w, "CCounterFileSystemVisitor"), maximum, count))


def collector(w, maximum=0, full=0, keep=0, names=(b"old",), room=1):
    v = w.alloc(w.vector([struct.pack("<Q", w.string(n)) for n in names], len(names) + room))
    return w.alloc(struct.pack("<QQB3xIB7x", vtable(w, "CVectorFileSystemVisitor"), v, full, maximum, keep))


for what in ("VisitFile", "VisitDirectory"):
    case(f"?{what}@CCounterFileSystemVisitor@@UEAA_NPEBD0@Z", "bool",
         [(lambda w, m=m, c=c: [counter(w, m, c), 0, 0]) for m in (0, 1, 2, 5) for c in (0, 1, 3, 2**32 - 1)])
    case(f"?{what}@CVectorFileSystemVisitor@@UEAA_NPEBD0@Z", "bool",
         [(lambda w, m=m, f=f, k=k, room=room: [collector(w, m, f, k, room=room), w.cstr(b"C:\\Full\\Name\xc9"), w.cstr("NAME")])
          for m in (0, 1, 2, 3) for f in (0, 1) for k in (0, 1) for room in (0, 1)], fakes=FILLED)
WHERE = [b"C:\\Game\\*.txt", b"C:\\Game\\*", b"C:\\Game\\*.*", b"C:\\Nowhere\\*", b"*.txt", b"*", b"", b"C:\\Game\\", b"C:\\Game\\none", b"C:\\Game/x",
         b"C:x", b"C:\\Game\\Sub\\*"]
FLAGS = [(f, d, r) for f in (0, 1) for d in (0, 1) for r in (0, 1)]
case(f"?Visit{FS}XAEAVIFileSystemVisitor@@PEBD_N22@Z", "void",
     [(lambda w, p=p, f=f, m=m: [native(w), collector(w, m, m & 1), w.cstr(p), *f]) for p in WHERE for f in FLAGS for m in (0, 2, 3, 5)])
STR = lambda w, s: w.alloc(struct.pack("<Q", s))  # noqa: E731


def wstring(w, s):
    if not s:
        return 0
    d = s.encode("utf-16-le")
    return w.alloc(struct.pack("<QQQ", 1, len(s), len(s) + 1) + d + b"\0\0")


case("?VisitHelper@@YA_NAEAVIFileSystemVisitor@@AEAV?$ndStringBase@G@@AEBV2@_N33AEAV?$ndStringBase@D@@@Z", "bool",
     [(lambda w, p=p, q=q, f=f, m=m: [collector(w, m, m & 1), STR(w, wstring(w, p)), STR(w, wstring(w, q)), *f, STR(w, 0)])
      for p in ("", "C:\\Game\\", "x\\") for q in ("", "*", "*.txt") for f in FLAGS for m in (0, 2, 4, 5)])
case(f"?FindFiles{FS}XPEBDAEA{VEC}_N22H2@Z", "void",
     [(lambda w, p=p, f=f, m=m, k=k: [native(w), w.cstr(p), w.alloc(w.vector([STR8(w, b"was here")])), *f, m, k])
      for p in WHERE[:6] for f in FLAGS for m, k in ((0, 0), (3, 1))])
STR8 = lambda w, s: struct.pack("<Q", w.string(s))  # noqa: E731
case(f"?Delete{FS}_NPEBD_N@Z", "bool", [(lambda w, p=p, r=r: [native(w), w.cstr(p), r]) for p in WHERE for r in (0, 1) if b"\\" in p])
case(f"?RemoveDirectoryA{FS}_NPEBD_N@Z", "bool",
     [(lambda w, p=p, r=r: [native(w), w.cstr(p), r]) for p in (b"C:\\Game", b"C:\\Game\\Sub", b"C:\\Game\\Sub.dir", b"c:\\none", b"", b"missing")
      for r in (0, 1)],
     imports={"GetFileAttributesA": by_name("GetFileAttributesA", lambda n: attributes(n[0]) if b"." in n[0] and b".dir" not in n[0] else 0x30 if b"none" not in n[0] else 0x20)})
