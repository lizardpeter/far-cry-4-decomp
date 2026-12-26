"""P0133: the player's folders are <game>\\Saved, and the language is kept there, not in the registry."""
import struct

import test_core_file_path as path_cases
from session import Session

MODULE = ["C:\\Zo\u00eb \u0416\\FC4\\bin\\FC64.dll"]
RESET = "?ResetWithPath_Native@CNomadPath@@AEAAXPEBD@Z"
SUFFIX = "?SetPersonalPathGameSuffix@CNomadPath@@QEAAXPEBD@Z"
SAVE = "?NomadSaveUILaguage@@YA_NKW4Enum@ELanguages@@@Z"
DETECT = "?NomadDetectRegion@@YA?AW4Enum@ERegion@@PEAW41ELanguages@@@Z"
PERSONAL, PERSONAL_ROOT, DATA, DATA_ROOT = 6, 7, 8, 9  # which string of CNomadPath
ini = {}
installed = {}  # product: language


def module_name(r):
    r.write(r.arg(1), (MODULE[0] + "\0").encode("utf-16-le"))
    return len(MODULE[0])


def to_utf8(r):
    data = r.m.wstr(r.arg(2)).encode("utf-8") + b"\0"
    assert r.arg(0) & 0xFFFFFFFF == 65001 and len(data) <= r.arg(5) & 0xFFFFFFFF
    r.write(r.arg(4), data)
    return len(data)


def never(r):
    raise AssertionError("asks Windows for the user's folders")


WIN = {**path_cases.IMPORTS, "GetModuleHandleW": lambda r: 0x180000000, "GetModuleFileNameW": module_name,
       "WideCharToMultiByte": to_utf8, "SHGetFolderPathW": never}


def string(s, p, i):
    block = s.m.u64(p + 8 + 8 * i)
    return s.m.cstr(block + 24).decode() if block else ""


def folders(call):
    with Session(call) as s:
        p = path_cases.paths(s.w, s1=b"C:\\Game\\")
        s.run(RESET, [p, 0])
        saved = "C:\\Zo\u00eb \u0416\\FC4\\Saved"
        assert [string(s, p, i) for i in (PERSONAL_ROOT, DATA_ROOT)] == [saved] * 2, string(s, p, PERSONAL_ROOT)
        assert [string(s, p, i) for i in (PERSONAL, DATA)] == [saved + "\\"] * 2
        assert string(s, p, 2) == "C:\\Game\\data_win32\\", "the game's own folders stay"
        for suffix, want in (("My Games\\Far Cry 4\\Ajay\\", "Ajay\\"), ("My Games\\Far Cry 5\\x", "My Games\\Far Cry 5\\x"), ("", "")):
            s.run(SUFFIX, [p, s.w.cstr(suffix.encode())])
            assert string(s, p, PERSONAL) == string(s, p, DATA) == saved + "\\" + want


def write_ini(r):
    section, key, value, path = (r.m.wstr(r.arg(i)) for i in range(4))
    assert path == "C:\\Zo\u00eb \u0416\\FC4\\Saved\\fc4_enhanced.ini", path
    ini[section, key] = value
    return 1


def read_ini(r):
    assert r.m.wstr(r.arg(5)).endswith("\\Saved\\fc4_enhanced.ini")
    value = ini.get((r.m.wstr(r.arg(0)), r.m.wstr(r.arg(1))), r.m.wstr(r.arg(2)))[:(r.arg(4) & 0xFFFFFFFF) - 1]
    r.write(r.arg(3), (value + "\0").encode("utf-16-le"))
    return len(value)


def registry(r):
    product = r.arg(0) & 0xFFFFFFFF
    if product not in installed:
        return 0
    if r.arg(1):
        r.write(r.arg(1), struct.pack("<I", installed[product]))
    return 1


LANGUAGE = {"imports": {**WIN, "WritePrivateProfileStringW": write_ini, "GetPrivateProfileStringW": read_ini,
                        "RegOpenKeyExA": never, "RegSetValueExA": never},
            "fakes": {"?checkProductIdInRegistry@@YA_NKPEAW4Enum@ELanguages@@@Z": registry}}


def language(call):
    def detect():
        with Session(call) as s:
            out = s.w.alloc(b"\xEE" * 4)
            return s.run(DETECT, [out], "u32") & 0xFFFFFFFF, struct.unpack("<I", s.m.read(out, 4))[0]

    for product, region in ((None, 0xFFFF), (0x1A4, 10), (0x3CC, 9), (0x3CB, 8)):
        ini.clear(), installed.clear()
        if product:
            installed[product] = 7
        assert detect() == (region, 7 if product else 0xFFFF), "nothing picked: as the original"
        for picked in (0, 2, 16, 21):
            with Session(call) as s:
                assert s.run(SAVE, [0x1A4, picked], "u32") & 0xFF == 1
            assert detect() == (region, picked), "what was picked is there at the next start"
        ini["game", "language"] = "en-USA"
        assert detect()[1] == (7 if product else 0xFFFF), "an unknown one is no choice"
    with Session(call) as s:
        assert s.run(SAVE, [0x1A4, 0xFFFF], "u32") & 0xFF == 0
    ini.clear(), installed.clear()


CASES = [{"name": RESET, "ret": "void", "imports": WIN, "check": folders},
         {"name": SUFFIX, "ret": "void", "imports": WIN,
          "same": [(lambda w, x=x: [path_cases.paths(w, s7=b"C:\\r", s9=b"C:\\q"), w.cstr(x)]) for x in (b"", b"x\\", b"My Games")], "check": folders},
         {"name": SAVE, "ret": "u32", **LANGUAGE, "check": language},
         {"name": DETECT, "ret": "u32", **LANGUAGE, "check": language}]
