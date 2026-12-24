"""code/core/file/archivemanager.cpp"""
import struct

from filefixtures import DEVICE, FILLED, PRINTF, archive, file_manager, file_system, log, nomad_path, vtable

CASES = []
MANAGER = "?ms_instance@CNomadArchiveManager@@2PEAV1@EA"
INFOS, INFO = 0x18, 0x90
STRING = lambda w, s: struct.pack("<Q", w.string(s))  # noqa: E731


def case(name, ret, inputs, **more):
    more["imports"] = {**PRINTF, "strncpy": strncpy, **more.get("imports", {})}
    CASES.append({"name": name, "ret": ret, "inputs": inputs, **more})


def strncpy(r):
    n = r.arg(2)
    r.write(r.arg(0), (r.cstr(1) + bytes(n))[:n])
    return r.arg(0)


def manager(w, infos={}, levels=(b"one", b"two")):
    """infos: {place: (name, archive, flags, priority, layer, next layer)}"""
    m = w.alloc(struct.pack("<Q", vtable(w, "CNomadArchiveManager")) + w.vector([STRING(w, s) for s in levels]) + bytes(INFO * 62 + 8))
    for i, (name, a, *numbers) in infos.items():
        w.write(m + INFOS + INFO * i, name.ljust(120, b"\0") + struct.pack("<QIIii", a, *numbers))
    w.u64(w.va(MANAGER), m)
    file_system(w)
    nomad_path(w)
    file_manager(w)
    return m


CLOSED = {"?ArchiveClose@CFileManager@@QEAAXPEAVCNomadArchive@@@Z": lambda r: log(r, "ArchiveClose", r.arg(1))}


def opened(r):
    log(r, "ArchiveOpen", r.cstr(1), r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFF, r.arg(4), r.i32(5), r.arg(6) & 0xFF)
    return 0 if b"bad" in r.cstr(1) else 0xAAA


OPENED = {"?ArchiveOpen@CFileManager@@QEAAPEAVCNomadArchive@@PEBDH_NPEAV2@H1@Z": opened}
case("??0CNomadArchiveManager@@QEAA@XZ", "ptr", [lambda w: [w.alloc(b"\xCD" * 0x2300)]], fakes=FILLED)
SOME = {0: (b"a", 0x100, 0, 0, 0, 0), 7: (b"b", 0x107, 0x22, 5, 0, 0), 61: (b"c", 0x13D, 2, 0, 0, 0)}
case("??1CNomadArchiveManager@@UEAA@XZ", "void", [lambda w: [manager(w, SOME)], lambda w: [manager(w)]], fakes=CLOSED)
case("?InitArchives@CNomadArchiveManager@@QEAAXW4Enum@ELanguages@@@Z", "void",
     [(lambda w, n=n: [manager(w, SOME), n]) for n in (0, 7)],
     fakes={"?ArchiveOpen@CNomadArchiveManager@@QEAAPEAVCNomadArchive@@W4eArchiveType@1@PEBDW4Enum@ELanguages@@H_NH@Z": lambda r: log(
         r, "open", *(r.arg(i) & 0xFFFFFFFF for i in (1, 2, 3, 4)), r.arg(5) & 0xFF, r.i32(6))})
NAMES = [b"sound_%lang%.dat", b"%lang%", b"%lang%%lang%", b"none.dat", b"", b"a%lan%lang%x", b"%LANG%"]
case("?MakeLanguageFileName@@YA_NW4Enum@ELanguages@@PEAD@Z", "bool",
     [(lambda w, n=n, i=i: [i, w.alloc(n + bytes(60))]) for n in NAMES for i in (*range(24), 100, 0xFFFF)])
case("?MakeClonedFileName@CNomadArchiveManager@@SAXHPEAD@Z", "void",
     [(lambda w, n=n, i=i: [i, w.alloc(n + bytes(20))]) for n in (b"sound.dat", b"a.data.dat", b"x", b"", b".dat") for i in (0, 1, -1)])
FILES = [b"common.dat", b"sound_%lang%.dat", b"missing_%lang%.dat", b"missing.dat", b"bad.dat", None]


def exists(r):
    log(r, "FileExist", r.cstr(1))
    return int(b"missing" not in r.cstr(1) or b"english" in r.cstr(1))


case("?ArchiveOpen@CNomadArchiveManager@@QEAAPEAVCNomadArchive@@W4eArchiveType@1@PEBDW4Enum@ELanguages@@H_NH@Z", "ptr",
     [(lambda w, f=f, t=t, a=a, layer=layer, lang=lang:
       [manager(w, {t: (b"own_%lang%.dat", a, 3, 4, 9, layer)}), t, 0 if f is None else w.cstr(f), lang, 33, 1, -4])
      for f in FILES for t in (0, 9, 61) for a in (0, 0x777) for layer in (0, 1, -2) for lang in (0, 7, 0xFFFF)],
     fakes={**DEVICE, **CLOSED, **OPENED, "?FileExist@CNativeFileSystem@@UEAA_NPEBD@Z": exists})
case("?ArchiveClose@CNomadArchiveManager@@QEAAXW4eArchiveType@1@@Z", "void", [(lambda w, i=i: [manager(w, SOME), i]) for i in (0, 1, 7, 61)],
     fakes=CLOSED)
case("?ArchiveAdd@CNomadArchiveManager@@QEAAXW4eArchiveType@1@PEAVCNomadArchive@@@Z", "void",
     [(lambda w, i=i: [manager(w, SOME), i, 0x999]) for i in (0, 1, 61)])
case("?GetFreeDLCSlot@CNomadArchiveManager@@QEAA?AW4eArchiveType@1@_N@Z", "u32",
     [(lambda w, n=n, s=s: [manager(w, {22 + i: (b"", 1, 0, 0, 5, 6) for i in range(n)}), s]) for n in (0, 1, 39, 40) for s in (0, 1)])
SOUND = [b"sound_french.dat", b"D:\\x\\sound_Chinese_Traditional.dat", b"sound_turkish.dat", b"sound_klingon.dat", b"sound.dat", b"a_b/sound", b"_",
         None, b"english", b"x_english", b"dir_german.d\\y.dat"]
case("?GetCurrentLanguage@CNomadArchiveManager@@QEBA_NAEAW4Enum@ELanguages@@@Z", "bool",
     [(lambda w, n=n, i=i: [manager(w, {i: (b"", archive(w, name=n), 0, 0, 0, 0)}), w.alloc(b"\xCD" * 4)]) for n in SOUND for i in (5, 9, 4)])
