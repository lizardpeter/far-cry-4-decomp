"""code/core/file/path.cpp, code/platforms/windows/core/file/path_native.cpp and code/core/file/ifilesystem.cpp"""
import struct

from filefixtures import DEVICE, FILLED, LOCKS, MAIN_FS, NOMAD_PATH, PRINTF, file_system, log, vtable
from test_platforms_filesystem import PATHS

CASES = []
FIELDS = 14


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def paths(w, **fields):
    """The global CNomadPath, by the number of each string (m_exePath is 0)."""
    p = w.alloc(struct.pack("<Q", vtable(w, "CNomadPath"))
                + b"".join(struct.pack("<Q", w.string(fields.get(f"s{i}"))) for i in range(FIELDS)))
    w.u64(w.va(NOMAD_PATH), p)
    return p


def text(w, s):
    return w.alloc(struct.pack("<Q", w.string(s)))


def profile(r):
    log(r, "GetPrivateProfileStringA", *(r.cstr(i) for i in (0, 1, 2)), r.arg(4) & 0xFFFFFFFF, r.cstr(5))
    r.write(r.arg(3), (b"E:\\From Ini\\" if b"ini here" in r.cstr(5) else r.cstr(2)) + b"\0")
    return 5


def folder(r):
    log(r, "SHGetFolderPathW", *(r.arg(i) for i in range(4)))
    r.write(r.arg(4), "C:\\Users\\J\u00f6rg\\{}".format(r.arg(1)).encode("utf-16-le") + b"\0\0")
    return 0


def module_name(r):
    log(r, "GetModuleFileNameW", r.arg(0), r.arg(2) & 0xFFFFFFFF)
    r.write(r.arg(1), MODULE[0].encode("utf-16-le") + b"\0\0")
    return 1


def canonical(r):
    log(r, "PathCanonicalizeW", r.m.wstr(r.arg(1)))
    r.write(r.arg(0), r.m.wstr(r.arg(1)).replace("\\.\\", "\\").encode("utf-16-le") + b"\0\0")
    return 1


def wcstombs(r):
    s = r.m.wstr(r.arg(1))
    log(r, "wcstombs", s, r.arg(2))
    if any(ord(c) > 255 for c in s):
        return 2**64 - 1
    r.write(r.arg(0), s.encode("latin1") + b"\0")
    return len(s)


def wctomb(r):
    c = r.arg(1) & 0xFFFF
    if c == 0x3041:
        r.write(r.arg(0), b"too long a character")
        return 9
    if c > 255:
        return 2**64 - 1
    r.write(r.arg(0), bytes([c]))
    return 1


MODULE = ["C:\\Games\\.\\FC4\\bin\\FarCry4.exe"]
IMPORTS = {**PRINTF, "GetPrivateProfileStringA": profile, "SHGetFolderPathW": folder, "GetModuleHandleW": lambda r: 0x4000 + r.arg(0),
           "GetModuleFileNameW": module_name, "PathCanonicalizeW": canonical, "wcstombs": wcstombs, "wctomb": wctomb,
           "___mb_cur_max_func": lambda r: 5}
ALTERNATE = "?ms_alternateModulePath@CNomadPath@@0V?$ndStringBase@G@@A"
MODULES = [None, "", "D:\\alt\\bin\\x.exe", "D:\\\u3042\u3041\u00e9\\b.exe", "\u3042", "noslash", "D:\\ends\\"]


def alternate(w, s):
    block = 0 if s is None else w.alloc(struct.pack("<QQQ", 1, len(s), len(s) + 1) + s.encode("utf-16-le") + b"\0\0")
    w.u64(w.va(ALTERNATE), block)


case("??1CNomadPath@@MEAA@XZ", "void", [lambda w: [paths(w)], lambda w: [paths(w, **{f"s{i}": b"text %d" % i for i in range(FIELDS)})],
                                        lambda w: [paths(w, s3=b"x", s13=b"y")]])
case("??0CNomadPath@@IEAA@XZ", "ptr", [(lambda w, m=m: (alternate(w, m), [w.alloc(b"\xCD" * 0x78)])[1]) for m in MODULES], imports=IMPORTS)
case("?DetermineExePath@CNomadPath@@SAXPEAD@Z", "void",
     [(lambda w, m=m: (alternate(w, m), [w.alloc(b"\xCD" * 0x104)])[1]) for m in MODULES], imports=IMPORTS)
case("?RemoveFileSpec@CNomadPath@@SA_NPEAD@Z", "bool", [lambda w: [0]] + [(lambda w, p=p: [w.alloc(p + b"\0" * 4)]) for p in PATHS])
EXES = [p for p in PATHS if b"\\" in p or b"/" in p or b"bin" in p]
case("?ComputeMainPathFromExePath@CNomadPath@@SAXAEBV?$ndStringBase@D@@AEAV2@@Z", "void",
     [(lambda w, p=p, m=m: [text(w, p), text(w, m)]) for p in EXES[:60] + [None, b"C:\\ini here\\bin\\"] for m in (None, b"old")],
     imports=IMPORTS)
MAINS = [b"", b"C:\\Game\\", b"C:/Game/", b"C:\\Game", b"x"]
SETS = [{}, {f"s{i}": b"text %d" % i for i in range(FIELDS)}]
case("?ResetWithPath@CNomadPath@@QEAAXPEBD@Z", "void",
     [(lambda w, p=p, s=s: [paths(w, **s), w.cstr(p)]) for p in MAINS for s in SETS], imports=IMPORTS)
case("?ResetWithPath_Native@CNomadPath@@AEAAXPEBD@Z", "void",
     [(lambda w, p=p, s=s: [paths(w, **{**s, "s1": p}), 0]) for p in MAINS + [None] for s in SETS], imports=IMPORTS)
case("?SetGenericDataPath@CNomadPath@@QEAAXPEBD@Z", "void",
     [(lambda w, p=p, s=s: [paths(w, **s), w.cstr(p)]) for p in MAINS for s in SETS + [{"s11": b"generated"}]])
case("?SetPersonalPathGameSuffix@CNomadPath@@QEAAXPEBD@Z", "void",
     [(lambda w, p=p, s=s: [paths(w, **s), w.cstr(p)]) for p in (b"", b"My Games\\FC4") for s in SETS])
USER = [None, b"", b"%", b"%%", b"%APPDATA%", b"%MYDOCS%\\x", b"a%APPDATA%\\%MYDOCS%", b"%HOME%\\%MYDOCS%", b"%APPDATA", b"100% and %MYDOCS%",
        b"%appdata%", b"x%MYDOCS%", b"end%", b"%APPDATA2%", b"%MYDOC%"]
case("?ExtractUserPaths@CNomadPath@@SAXAEAV?$ndStringBase@D@@@Z", "void",
     [(lambda w, p=p, s=s: (paths(w, **s), [text(w, p)])[1]) for p in USER for s in SETS])

# --- ifilesystem.cpp
IFS = "@IFileSystem@@"
case(f"?SetInstance{IFS}SAPEAV1@PEAV1@@Z", "ptr",
     [lambda w: (file_system(w), [0])[1], lambda w: (file_system(w), [w.alloc(struct.pack("<Q", vtable(w, "CNativeFileSystem")))])[1],
      lambda w: [w.alloc(struct.pack("<Q", vtable(w, "CNativeFileSystem")))]], observe={"??1?$StaticArray@H$0BA@K@Motion@@QEAA@XZ": 1})
for name, extra in ((f"?InitRPC{IFS}UEAA_NAEAV?$ndStringBase@D@@AEBV2@@Z", 0),
                    (f"?InitRPCWithVersion{IFS}UEAA_NAEAV?$ndStringBase@D@@AEBV2@KK@Z", 2)):
    case(name, "bool", [(lambda w, m=m, e=extra: (paths(w, s1=m), [file_system(w), text(w, b"old"), 0] + [1] * e)[1])
                        for m in (None, b"C:\\Game\\")])
HANDLES = (5, 6, 7)
AT = (0, 9, 2**40, 2**64 - 2, 2**64 - 1)
case(f"?ReadFileAt{IFS}UEAA_N_KHPEAXKPEAK@Z", "bool",
     [(lambda w, h=h, o=o: [file_system(w), o, h, w.alloc(40), 31, w.alloc(8)]) for h in HANDLES for o in AT], fakes=DEVICE)
case(f"?WriteFileAt{IFS}UEAA_N_KHPEBXKPEAK@Z", "bool",
     [(lambda w, h=h, o=o: [file_system(w), o, h, w.cstr("0123456789"), 7, w.alloc(8)]) for h in HANDLES for o in AT], fakes=DEVICE)
BYTES = lambda w, n: w.alloc(w.vector([bytes([i]) for i in range(n)]))  # noqa: E731
case("?ReadPrivateRPC@IFileSystem@@AEAA_N_KHAEAV?$ndVector@EVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@KPEAK@Z", "bool",
     [(lambda w, h=h, n=n, o=o: [file_system(w), 5, h, BYTES(w, o), n, w.alloc(8)]) for h in HANDLES for n in (0, 3, 40) for o in (0, 3, 9)],
     fakes=DEVICE)
case("?WritePrivateRPC@IFileSystem@@AEAA_N_KHAEBV?$ndVector@EVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@PEAK@Z", "bool",
     [(lambda w, h=h, o=o: [file_system(w), 5, h, BYTES(w, o), w.alloc(8)]) for h in HANDLES for o in (0, 3, 9)], fakes=DEVICE)
GEAR = "V?$GearBasicString@DV?$TagMarker@$0A@@Gear@@VGearDefaultContainerInterface@2@@Gear@@"
ASSIGN = "??$AssignFromCharType@D@?$GearBasicString@DV?$TagMarker@$0A@@Gear@@VGearDefaultContainerInterface@2@@Gear@@AEAAAEBV01@PEBD_K@Z"
ASSIGNED = {ASSIGN: lambda r: (log(r, "assign", r.arg(0), r.cstr(1), r.arg(2)), r.arg(0))[1]}
case(f"?MakeFullPathRPC{IFS}AEAAXAEA{GEAR}PEBD1@Z", "void",
     [(lambda w, p=p: [file_system(w), w.alloc(24), w.cstr(p), w.cstr("D:\\r\\")]) for p in PATHS[:30]], fakes=ASSIGNED, imports=PRINTF)
case(f"?MakePathValidRPC{IFS}AEAAXAEA{GEAR}PEBD@Z", "void",
     [(lambda w, p=p: [file_system(w), w.alloc(24), w.cstr(p)]) for p in PATHS[:30]], fakes=ASSIGNED)
case(f"?ConvertPathRPC{IFS}AEAAXPEBDAEA{GEAR}@Z", "void",
     [(lambda w, p=p: [file_system(w), w.cstr(p), w.alloc(24)]) for p in PATHS[:30]], fakes=ASSIGNED)
case(f"?isFullPath{IFS}QEAA_NPEBD@Z", "bool", [(lambda w, p=p: [0, w.cstr(p)]) for p in PATHS])
FILES = [(b"from.dat", b"to.dat"), (b"missing", b"to.dat"), (b"from.dat", b"missing")]
case(f"?ExtractFilePart{IFS}UEAA_NPEBD0_K1@Z", "bool",
     [(lambda w, a=a, b=b, n=n: [file_system(w), w.cstr(a), w.cstr(b), 7, n]) for a, b in FILES for n in (0, 5, 200)], fakes=DEVICE)
case(f"?ExtractFilePartFromHandle{IFS}UEAA_NHPEBD_K1PEAUSMD5Digest@@@Z", "bool",
     [(lambda w, h=h, b=b, n=n, d=d: [file_system(w), h, w.cstr(b), 2**33, n, w.alloc(16) if d else 0])
      for h in (-1, *HANDLES) for b in (b"to.dat", b"missing") for n in (0, 5, 200) for d in (0, 1)], fakes=DEVICE)
