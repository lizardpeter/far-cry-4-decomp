"""P0111, P0112, P0113: files by their names in UTF-8, and paths longer than their buffers.

The Win32 stand-ins are those of tests/differential, which log each call. The W ones log the same as the A ones do, so an
ASCII name has to give the same calls as in the original."""
import struct

import filefixtures as fx
import test_core_file_file as file_cases
import test_core_file_filemanager as manager_cases
import test_core_file_path as path_cases
import test_platforms_filesystem as fs_cases
from session import Session

ANSI = "cp1252"
FS, FM = "@CNativeFileSystem@@UEAA", "@CFileManager@@"
FOLDER = "C:\\Users\\Zo\u00eb \u0416\u5b57\\Saved"  # ë is in the code page, Ж and 字 aren't
WIDE = []  # the names the W functions got


def to_wide(r):
    page, flags, size, room = (r.arg(i) & 0xFFFFFFFF for i in (0, 1, 3, 5))
    assert size == 0xFFFFFFFF
    raw = r.cstr(2)
    try:
        text = raw.decode("utf-8" if page == 65001 else ANSI, "strict")
    except UnicodeDecodeError:
        assert flags == 8, "bad UTF-8 isn't asked to be refused"
        return 0
    data = text.encode("utf-16-le") + b"\0\0"
    if len(data) > 2 * room:
        return 0
    r.write(r.arg(4), data)
    return len(data) // 2


def to_bytes(r):
    page, text = r.arg(0) & 0xFFFFFFFF, wide(r, 2)
    data = text.encode("utf-8" if page == 65001 else ANSI, "replace") + b"\0"
    if len(data) > (r.arg(5) & 0xFFFFFFFF):
        return 0
    r.write(r.arg(4), data)
    if r.arg(7):
        r.write(r.arg(7), struct.pack("<I", page == 0 and "?" in data.decode(ANSI) and "?" not in text))
    return len(data)


def wide(r, i):
    s = r.m.wstr(r.arg(i))
    return s if isinstance(s, str) and "\0" not in s else bytes(s, "utf-16-le").decode("utf-16-le")


class AsAnsi:
    """The registers for an A function's stand-in, with the names of a W function in UTF-8."""

    def __init__(self, r, names):
        self.r, self.m = r, r.m
        self.names = {i: wide(r, i) for i in range(names)}
        WIDE.append(tuple(self.names.values()))

    def __getattr__(self, name):
        return getattr(self.r, name)

    def cstr(self, i):
        return self.names[i].encode() if i in self.names else self.r.cstr(i)


def as_wide(fake, names=1):
    return lambda r: fake(AsAnsi(r, names))


def create(r):
    share = r.arg(2) & 0xFFFFFFFF
    fs_cases.log(r, "CreateFileA", r.cstr(0), r.arg(1) & 0xFFFFFFFF, share & 3, *(r.arg(i) & 0xFFFFFFFF for i in range(3, 6)))
    return 2**64 - 1 if b"missing" in r.cstr(0) else 0x7000_0000 + len(r.cstr(0))


def close(r):
    if r.arg(0) != 2**64 - 1:  # the original closes that too
        fs_cases.log(r, "CloseHandle", r.arg(0))
    return int(r.arg(0) != 6)


def imports(case):
    had = {**fs_cases.WIN, **fx.PRINTF, "CreateDirectoryA": fs_cases.make_directory, "CopyFileA": fs_cases.copied, **case.get("imports", {})}
    had |= {"CreateFileA": create, "CloseHandle": close, "FormatMessageA": lambda r: 0}
    if "CreateDirectoryA" not in case.get("imports", {}):
        had["GetLastError"] = lambda r: 0
    names = {"CopyFile": 2, "MoveFile": 2}
    return had | {k[:-1] + "W": as_wide(had[k], names.get(k[:-1], 1)) for k in (
        "GetFileAttributesExA", "CreateFileA", "GetFileAttributesA", "SetFileAttributesA", "MoveFileA", "CreateDirectoryA", "CopyFileA")} | {
        "MultiByteToWideChar": to_wide, "WideCharToMultiByte": to_bytes,
        "DeleteFileW": lambda r: (WIDE.append((wide(r, 0),)), had["DeleteFileA"](AsAnsi(r, 1)))[1]}


def original_case(module, name):
    return next(c for c in module.CASES if c["name"] == name)


CASES = []


def native(name, check, leave_out=()):
    c = original_case(fs_cases, name)
    CASES.append({**c, "imports": imports(c), "same": [x for i, x in enumerate(c["inputs"]) if i not in leave_out], "check": check})


def utf8(path):
    return path.encode()


def names_reach_windows(*rest, names=1):
    """The replacement passes on every character of the path; what isn't UTF-8 is still taken for ANSI."""
    def check(call):
        for path, raw in ((FOLDER + "\\a.sav", None), ("C:\\Zo\u00eb.sav", "C:\\Zo\u00eb.sav".encode(ANSI))):
            WIDE.clear()
            raw = raw or utf8(path)
            call(lambda w: [fs_cases.native(w), *(w.cstr(raw) for _ in range(names)),
                            *(w.alloc(v) if isinstance(v, bytes) else v for v in rest)])
            assert WIDE and all(n == (path,) * len(n) for n in WIDE), f"Windows gets {WIDE} for {path}"
    return check


native(f"?GetFileInfo{FS}_NPEBDAEAUSFileInfo@IFileSystem@@@Z", names_reach_windows(fs_cases.JUNK))
native(f"?GetFileInfo{FS}_NPEBDAEAUSFullFileInfo@IFileSystem@@@Z", names_reach_windows(fs_cases.JUNK))
native(f"?SetFileTime{FS}_NPEBD_K11@Z", names_reach_windows(1, 2, 3))
native(f"?OpenCreateFile{FS}HPEBDK@Z", names_reach_windows(1))
native(f"?DoCopyFile{FS}_NPEBD0_N@Z", names_reach_windows(1, names=2))
native(f"?FileExist{FS}_NPEBD@Z", names_reach_windows())
native(f"?DoDeleteFile{FS}_NPEBD@Z", names_reach_windows())
native(f"?Move{FS}_NPEBD0_N@Z", names_reach_windows(1, names=2))
native(f"?SetFileAttributesA{FS}_NPEBDK@Z", names_reach_windows(0x80))
native(f"?GetFileAttributesA{FS}_NPEBDAEAK@Z", names_reach_windows(fs_cases.JUNK))


def directories(call):
    path = "C:\\Users\\missing \u0416\\Far Cry 4\\save.dat"
    WIDE.clear()
    assert call(lambda w: [fs_cases.native(w), w.cstr(utf8(path))]) == 1
    made = [n[0] for n in WIDE][1:]
    assert made == ["C:", "C:\\Users", "C:\\Users\\missing \u0416", "C:\\Users\\missing \u0416\\Far Cry 4"], made
    for n in (0x104, 0x110, 0x118, 1000):  # the original writes over its return address
        name = b"C:\\missing\\" + b"d" * n + b"\\x"
        assert call(lambda w: [fs_cases.native(w), w.cstr(name)]) == 1, f"a directory of {n} characters isn't made"
    assert call(lambda w: [fs_cases.native(w), w.cstr(b"C:\\missing\\" + b"d" * 2000 + b"\\x")]) == 0, "too long, but made"


native(f"?MakeSureDirectoryExist{FS}_NPEBD@Z", directories, leave_out=[13])  # there a stand-in's success is 2


def visited(call):
    """Names below a directory with letters of more than one byte"""
    fs_cases.TREE["c:\\\u0436\u0436\\"] = ["Map.fc4map", "Sub"]
    fs_cases.LISTS.append("c:\\\u0436\u0436\\")
    try:
        with Session(call) as s:
            fs = fs_cases.native(s.w)
            v = s.w.alloc(s.w.vector([struct.pack("<Q", 0)], 4))
            it = s.w.alloc(struct.pack("<QQB3xIB7x", fs_cases.vtable(s.w, "CVectorFileSystemVisitor"), v, 0, 0, 1))
            s.run(VISIT, [fs, it, s.w.cstr(utf8("c:\\\u0416\u0416\\*")), 1, 1, 0])
            data, n = struct.unpack("<QI", s.m.read(v, 12))
            got = [bytes(s.m.cstr(s.m.u64(data + 8 * i) + 24)) for i in range(1, n)]
            assert got == [b"Map.fc4map", b"Sub"], f"found {got}"
    finally:
        fs_cases.LISTS.pop()
        del fs_cases.TREE["c:\\\u0436\u0436\\"]


VISIT = f"?Visit{FS}XAEAVIFileSystemVisitor@@PEBD_N22@Z"
native(VISIT, visited)


COLLECT = "?VisitFile@CVectorFileSystemVisitor@@UEAA_NPEBD0@Z"


def lower_case(call):
    for full, want in ((0, "\u00c9t\u00e9 \u0416.sav"), (1, "c:\\\u00c9 \u0416\\\u00c9t\u00e9 \u0416.sav")):
        with Session(call) as s:
            it = fs_cases.collector(s.w, full=full, names=())
            s.run(COLLECT, [it, s.w.cstr(utf8("C:\\\u00c9 \u0416\\\u00c9T\u00e9 \u0416.SAV")), s.w.cstr(utf8("\u00c9T\u00e9 \u0416.SAV"))], "bool")
            got = s.m.cstr(s.m.u64(s.m.u64(s.m.u64(it + 8))) + 24)
            assert got == utf8(want), f"{got} for {want}"


c = original_case(fs_cases, COLLECT)
CASES.append({**c, "same": [(lambda w, m=m, f=f, k=k, room=room: [fs_cases.collector(w, m, f, k, room=room), w.cstr(b"C:\\Full\\Name"), w.cstr("NAME")])
                            for m in (0, 1, 2, 3) for f in (0, 1) for k in (0, 1) for room in (0, 1)], "check": lower_case})


def delete_without_directory(call):
    call(lambda w: [fs_cases.native(w), w.cstr(b"loose.txt"), 1])
    asked = [c[1] for c in call.observed if c[0] == "FindFirstFileW"]
    assert asked and all(a.startswith(".\\") for a in asked), f"looks for {asked}"


native(f"?Delete{FS}_NPEBD_N@Z", delete_without_directory)


def remove_tree(call):
    """Its strings are built differently, so only the calls are compared."""
    for path in (b"C:\\Game\\Sub", b"C:\\Game\\Sub.dir"):
        for force in (0, 1):
            args = lambda w: [fs_cases.native(w), w.cstr(path), force]  # noqa: E731,B023
            done = []
            for original in (True, False):
                result = call(args, original=original)
                done.append((result, [(c[0].replace("DeleteFileA", "DeleteFileW"), c[1] if isinstance(c[1], bytes) else c[1].encode(), *c[2:])
                                      for c in call.observed if "File" in c[0] or "Directory" in c[0]]))
            assert done[0] == done[1], f"{path}: original {done[0]}, ours {done[1]}"
    assert call(lambda w: [fs_cases.native(w), w.cstr(b"C:\\none"), 1]) == 0


native(f"?RemoveDirectoryA{FS}_NPEBD_N@Z", remove_tree, leave_out=range(100))


# --- P0111
def too_long(call):
    root = b"D:\\game\\data_win32\\"
    for size, room in ((-1, 0x104), (0x104, 0x104), (64, 64)):
        for name in (room - len(root) - 1, room - len(root), room, 3000):
            with Session(call) as s:
                fm = manager_cases.world(s.w)
                out = s.w.alloc(b"\xEE" * 0x1000)
                s.run(ABSOLUTE, [fm, s.w.cstr(b"n" * name), out, size])
                got = s.m.read(out, 0x1000)
                fits = len(root) + name < room
                assert got.split(b"\0")[0] == (root.lower() + b"n" * name if fits else b""), f"{name} characters for {room}"
                assert got[room:] == b"\xEE" * (0x1000 - room), f"{name} characters are written past {room}"


ABSOLUTE = f"?MakeAbsoluteFromDataPath{FM}QEBAXPEBDPEADH@Z"
LOG = {"WriteFile": lambda r: 1}
manager_world = [(lambda w, p=p, n=n: [manager_cases.world(w), w.cstr(p), manager_cases.OUT(w), n])
                 for p in fs_cases.PATHS[:40] for n in (-1, 0x104, 100)]
CASES.append({"name": ABSOLUTE, "ret": "void", "fakes": fx.DEVICE, "imports": {**fx.PRINTF, **LOG}, "same": manager_world, "check": too_long})


def format_edge(call):
    for n, fits in ((9, True), (10, False), (11, False)):
        with Session(call) as s:
            out = s.w.alloc(b"\xEE" * 32)
            s.run(FORMAT, [0, s.w.cstr(b"A" * n), out, 10])
            got = s.m.read(out, 32)
            assert got == (b"a" * 9 + b"\0" + b"\xEE" * 22 if fits else b"\0" + b"\xEE" * 31), f"{n} characters for 10: {got}"


FORMAT = f"?FormatPath{FM}QEBAXPEBDPEADH@Z"
CASES.append({"name": FORMAT, "ret": "void", "check": format_edge,
              "same": [(lambda w, p=p, n=n: [0, w.cstr(p), manager_cases.OUT(w), n]) for p in fs_cases.PATHS for n in (-1, len(p) + 1, len(p) - 1)
                       if n]})


def open_long(call):
    for access in (2, 0x22, 6):
        assert call(lambda w: [manager_cases.world(w), w.cstr(b"n" * 3000), access, 0]) == 0, "a name of 3000 characters is opened"
    assert call(lambda w: [manager_cases.world(w), w.cstr(b"C:\\" + b"n" * 3000), 2, 0]) != 0, "a full path needs no buffer"


OPEN = "?FileOpen@CFileManager@@UEAAPEAVIFile@@PEBDH_N@Z"
c = original_case(manager_cases, OPEN)
CASES.append({**c, "imports": {**c.get("imports", {}), **LOG}, "same": c["inputs"], "check": open_long})


def long_string(call):
    text = bytes(65 + i % 26 for i in range(5000))
    with Session(call) as s:
        for length, room, want in ((5000, 100, 100), (101, 100, 100), (100, 100, 100), (2, 3, 2), (20, 3, 3)):
            s.m.reset()
            f = fx.buffer_file(s.w, struct.pack("<I", length) + text[:length] + b"next")
            out = s.w.alloc(bytes(8))
            assert s.run(READ, [f, out, room], "bool") == 1, f"{length} characters for {room} fail"
            assert s.m.cstr(s.m.u64(out) + 24) == text[:want], f"{length} characters for {room}"
            assert s.m.u64(f + 0x28) == 4 + length, "what follows is read from the wrong place"
        s.m.reset()
        assert s.run(READ, [fx.buffer_file(s.w, struct.pack("<I", 0xFFFFFFFF) + b"abc"), s.w.alloc(bytes(8)), 100], "bool") == 0


READ = "?ReadString@IFile@@QEAA_NAEAV?$ndStringBase@D@@K@Z"
FITS = [(lambda w, s=file_cases.strings(n, n + 4), room=room: s(w, room)) for n in (0, 1, 20) for room in (20, 64, 300)]
CASES.append({"name": READ, "ret": "bool", "same": FITS, "check": long_string})

# --- P0113
short = {}


def short_name(r):
    path = wide(r, 0)
    data = (short.get(path, "") + "\0").encode("utf-16-le")
    r.write(r.arg(1), data)
    return len(data) // 2 - 1


def profile(r):
    path_cases.log(r, "GetPrivateProfileStringA", *(wide(r, i).encode() for i in (0, 1, 2)), wide(r, 5).encode())
    r.write(r.arg(3), ("E:\\From \u0416 Ini\\" if "ini here" in wide(r, 5) else wide(r, 2)).encode("utf-16-le") + b"\0\0")
    return 5


EXE = {**path_cases.IMPORTS, **LOG, "MultiByteToWideChar": to_wide, "WideCharToMultiByte": to_bytes, "GetShortPathNameW": short_name,
       "GetPrivateProfileStringW": profile}


def exe_path(call):
    long = "D:\\" + "\u5b57" * 90 + "\\bin\\x.exe"  # 3 bytes each
    short[long] = "D:\\ZI~1\\bin\\x.exe"
    for module, want in (("D:\\Zo\u00eb \u0416\u5b57\\bin\\x.exe", "D:\\Zo\u00eb \u0416\u5b57\\bin\\"), (long, "D:\\ZI~1\\bin\\"),
                         ("E:" + long[2:], "")):
        with Session(call) as s:
            path_cases.alternate(s.w, module)
            out = s.w.alloc(b"\xEE" * 0x200)
            s.run(DETERMINE, [out])
            got = s.m.read(out, 0x200)
            assert got.split(b"\0")[0] == utf8(want), f"{module}: {got.split(bytes(1))[0]}"
            assert got[260:] == b"\xEE" * (0x200 - 260), "more than 260 bytes are written"


DETERMINE = "?DetermineExePath@CNomadPath@@SAXPEAD@Z"
CASES.append({"name": DETERMINE, "ret": "void", "imports": {k: (v if k != "wcstombs" else lambda r: path_cases.wcstombs(Quiet(r))) for k, v in EXE.items()},
              "same": [(lambda w, m=m: (path_cases.alternate(w, m), [w.alloc(b"\xCD" * 0x104)])[1])
                       for m in (None, "", "D:\\alt\\bin\\x.exe", "noslash", "D:\\ends\\")], "check": exe_path})


class Quiet:
    """wcstombs without the log: ours has no such call"""

    def __init__(self, r):
        self.r, self.m = r, type("M", (), {"wstr": r.m.wstr, "calls": []})

    def __getattr__(self, name):
        return getattr(self.r, name)


def main_path(call):
    for exe, want in ((utf8("D:\\Zo\u00eb \u0416\\bin\\"), utf8("D:\\Zo\u00eb \u0416\\")), (b"D:\\" + b"x" * 252 + b"\\bin\\\\", b"D:\\" + b"x" * 252 + b"\\"),
                      (b"C:\\ini here\\bin\\", utf8("E:\\From \u0416 Ini\\"))):
        with Session(call) as s:
            out = path_cases.text(s.w, None)
            s.run(MAIN, [path_cases.text(s.w, exe), out])
            got = s.m.cstr(s.m.u64(out) + 24)
            assert got == want, f"{exe} gives {got}"


MAIN = "?ComputeMainPathFromExePath@CNomadPath@@SAXAEBV?$ndStringBase@D@@AEAV2@@Z"


def profile_a(r):
    path_cases.log(r, "GetPrivateProfileStringA", *(r.cstr(i) for i in (0, 1, 2)), r.cstr(5))
    r.write(r.arg(3), r.cstr(2) + b"\0")
    return 5


CASES.append({"name": MAIN, "ret": "void", "imports": {**EXE, "GetPrivateProfileStringA": profile_a}, "check": main_path,
              "same": [(lambda w, p=p, m=m: [path_cases.text(w, p), path_cases.text(w, m)]) for p in path_cases.EXES[:60] + [None]
                       for m in (None, b"old") if p is None or p.isascii()]})

VIDEO = "?Initialize@CBinkRenderResource@@UEAAXPEBDAEBVCBinkRenderResourceSettings@@@Z"
opened = []
SETTINGS = b"\1\0\0\0\1\0\0\0" + bytes(16) + struct.pack("<Q", 5)


def video(call):
    def open_from(root):
        opened.clear()
        call(lambda w: (manager_cases.world(w, data=utf8(root)), [player(w), w.cstr(b"videos\\intro.bik"), w.alloc(SETTINGS)])[1])
        return opened

    ansi, other = "D:\\Zo\u00eb\\data_win32\\", "D:\\\u0416\\data_win32\\"
    assert open_from(ansi) == [(ansi + "videos\\intro.bik").encode(ANSI)], opened
    short[other + "videos\\intro.bik"] = "D:\\ZHE~1\\DATA_W~1\\videos\\intro.bik"
    assert open_from(other) == [b"D:\\ZHE~1\\DATA_W~1\\videos\\intro.bik"], opened


def player(w):
    return w.alloc(struct.pack("<Q", w.alloc(struct.pack("<Q", 0x5FF100) * 16)) + bytes(0xC0))


BINK = {"BinkOpen": lambda r: (opened.append(bytes(r.cstr(0))), fx.log(r, "BinkOpen", bytes(r.cstr(0)), r.arg(1)), 0x77)[2],
        "BinkSetSoundSystem": lambda r: 1}
BINK_FAKES = {0x5FF100: lambda r: 0, "?SetBinkMemoryFunctions@@YAXXZ": lambda r: 0,
              "?InitializeCommon@CBinkRenderResourceBase@@IEAAXXZ": lambda r: 0, "?SetTracksToPlay@CBinkRenderResourceBase@@IEAAXXZ": lambda r: 0,
              f"?FileExist{FS}_NPEBD@Z": lambda r: 1}
CASES.append({"name": VIDEO, "ret": "void", "imports": {**EXE, **BINK}, "fakes": BINK_FAKES, "check": video,
              "same": [lambda w: (manager_cases.world(w), [player(w), w.cstr(b"videos\\a.bik"), w.alloc(SETTINGS)])[1]]})
