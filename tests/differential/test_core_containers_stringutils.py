"""code/core/containers/stringutils.cpp, stringutils.h"""
import importlib.util
import random
import struct
from pathlib import Path

_spec = importlib.util.spec_from_file_location("gear_strings", Path(__file__).with_name("test_core_strings_gear.py"))
g = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(g)

rng = random.Random(21)
S, W = "V?$ndStringBase@D@@", "V?$ndStringBase@G@@"
PATHS = ["", ".", "a", "a.b", "abc.def.ghi", "dir/file.tga", "dir\\file.xbt", "a/b\\c.d.e", "a\\b/c.d", "c:file.x", "c:\\f",
         ".hidden", "dir.x/file", "dir.x\\file", "end/", "end\\", "/", "\\", "x/.y", "graphics\\_common\\a.fake.xml"]
PATHS += ["".join(rng.choice("ab./\\:.") for _ in range(rng.randrange(1, 14))) for _ in range(60)]
TEXTS = ["", "a", "Hello, World", "\xe9t\xe9 \xff\x80", "aBcXyZ[]@`{", "x" * 40]


def cstr(s):
    return lambda w: 0 if s is None else w.cstr(s)


def args(*make):
    """One input: each argument a value or fn(world)"""
    return lambda w: [m(w) if callable(m) else m for m in make]


def string(s, t="D", refs=1, extra=0, stack=False):
    return lambda w: g.var(w, g.block(w, s, t, refs, extra), stack)


def out(stack=False):
    return lambda w: g.var(w, 0xCDCDCDCDCDCDCDCD, stack)


def strings(values, *rest, t="D"):
    """The string argument in its own block with and without room, in a shared one, and null"""
    kinds = [args(string(s, t, refs, extra), *rest) for s in values for refs, extra in ((1, 0), (1, 30), (2, 0))]
    return kinds + [args(string(None, t), *rest)]


def case(name, ret, inputs, **more):
    return {"name": f"?{name}", "ret": ret, "inputs": inputs, "fakes": g.FAKES, "imports": IMPORTS, **more}


def formatted(r, fmt, args_at):
    """printf's conversions the tests use, over a va_list"""
    out, i = "", 0
    while i < len(fmt):
        if fmt[i] != "%":
            out += fmt[i]
            i += 1
            continue
        raw = r.m.u64(args_at)
        args_at += 8
        i += 1
        if fmt[i] == "d":
            v = raw & 0xFFFFFFFF
            out += str(v - (1 << 32) if v >> 31 else v)
        elif fmt[i] == "s":
            out += r.m.cstr(raw).decode("latin1")
        else:
            raise ValueError(fmt)
        i += 1
    return out


def vsnprintf(wide):
    def model(r):
        fmt = g.wide_text(r, r.arg(2)) if wide else r.cstr(2).decode("latin1")
        text = formatted(r, fmt, r.arg(3))
        r.m.calls.append(("vsnprintf", r.arg(1)))
        n = r.arg(1)
        r.write(r.arg(0), g.enc((text + "\0")[:n], "G" if wide else "D"))
        return len(text) if len(text) <= n else -1
    return model


IMPORTS = {**g.IMPORTS, "_vsnprintf": vsnprintf(False), "_vsnwprintf": vsnprintf(True)}

WILD = ["", "*", "?", "??", "a", "a*", "*a", "a?", "?a", "*.tga", "*.*", "a*b*c", "a?c", "**a", "*?a", "ABC", "abc", "a*?", "b"]
NAMES = ["", "a", "b", "abc", "ABC", "aXbYc", "file.tga", "file.TGA", "ac", "aaa", "aab"]
REPLACE = [("a.b.c", ".", "--"), ("aaaa", "a", "aa"), ("aaaa", "aa", ""), ("abcabc", "bc", "X"), ("none", "zz", "y"),
           ("", "a", "b"), ("abab", "ab", "abab"), ("xyx", "x", "longer replacement text"), ("abc", "c", None)]
SUFFIXES = [cstr(s) for s in ("", "xbt", "long.extension", None)]

CASES = [
    case(f"Wide2Char@ndStringUtils@@YAXAEA{S}AEB{W}@Z", "void", [
        args(string(old), string(s, "G")) for s in TEXTS + ["\u20ac\u0416", "a\0b", None] for old in (None, "previous")]),
    case(f"Char2Wide@ndStringUtils@@YAXAEA{W}AEB{S}@Z", "void", [
        args(string(old, "G"), string(s)) for s in TEXTS + ["\xe2\x82\xac", None] for old in (None, "previous")]),
    case(f"Char2Wide@ndStringUtils@@YAXAEA{W}PEBD@Z", "void", [
        args(string(old, "G"), cstr(s)) for s in TEXTS + ["\xe2\x82\xac"] for old in (None, "previous")]),
    case(f"Char2Wide@ndStringUtils@@YAXAEB{S}AEAPEAG@Z", "void", [
        args(string(s), out()) for s in TEXTS + ["\xe2\x82\xac", "a\0b", None]]),
    case(f"Wide2Char@ndStringUtils@@YA?A{S}PEBG@Z", "ptr", [
        args(out(st), lambda w, s=s: g.text(w, s, "G")) for s in TEXTS + ["\u20ac", None] for st in (0, 1)]),
    case(f"printf@ndStringUtils@@YA?B{S}PEBDZZ", "ptr", [
        args(out(st), cstr(f), a, cstr("text"), 7) for f in ("", "plain", "%d", "[%d %s %d]") for a in (0, 2**32 - 5)
        for st in (0, 1)]),
    case(f"printf@ndStringUtils@@YA?B{W}PEBGZZ", "ptr", [
        args(out(st), lambda w, f=f: g.text(w, f, "G"), a, cstr("text"), 7)
        for f in ("", "plain", "%d", "[%d %s %d]") for a in (0, 2**32 - 5) for st in (0, 1)]),
    case("IsDigit@ndStringUtils@@YA_NPEBD_N@Z", "bool", [
        args(cstr(s), n) for s in (None, "", "-", "0", "9", "12345", "-7", "--7", "1a", "/", ":", "1-", "\xb1") for n in (0, 1)]),
    case(f"Replace@ndStringUtils@@YAXAEA{S}AEB{S.replace('V?$ndStringBase@D@@', 'V2@')}1@Z", "void", [
        args(string(a, "D", refs, extra), string(b), string(c)) for a, b, c in REPLACE for refs, extra in ((1, 0), (2, 9))]),
    case(f"StripFileExtension@ndStringUtils@@YAXAEA{S}@Z", "void", strings(PATHS)),
    case(f"StripFullFileExtension@ndStringUtils@@YAXAEA{S}@Z", "void", strings(PATHS)),
    case(f"StripFileName@ndStringUtils@@YAXAEA{S}@Z", "void", strings(PATHS)),
    case("FindExtension@ndStringUtils@@YAPEBDPEBD@Z", "ptr", [args(cstr(s)) for s in PATHS]),
    case("FindFullExtension@ndStringUtils@@YAPEBDPEBD@Z", "ptr", [args(cstr(s)) for s in PATHS]),
    case(f"ReplaceFullExtension@ndStringUtils@@YAXAEA{S}PEBD@Z", "void",
         [i for e in SUFFIXES for i in strings(PATHS[:45], e)]),
    case(f"GetRawFileName@ndStringUtils@@YAXAEA{S}@Z", "void", strings(PATHS)),
    case(f"ReplaceExtension@ndStringUtils@@YAXAEA{S}PEBD@Z", "void",
         [i for e in SUFFIXES for i in strings(PATHS[:45], e)]),
    case("ReplaceExtension@ndStringUtils@@YAXPEADPEBD@Z", "void", [
        args(lambda w, s=s: w.alloc(s.encode("latin1") + bytes(24)), e) for s in PATHS for e in SUFFIXES[:3]]),
    case("FindFileNameInPath@ndStringUtils@@YAPEBDPEBD@Z", "ptr", [args(cstr(s)) for s in PATHS]),
    case("MatchWildcard@ndStringUtils@@YA_NPEBD0_N@Z", "bool", [
        args(cstr(s), cstr(p), c) for s in NAMES for p in WILD for c in (0, 1)]),
    case(f"FindPathIndex@ndStringUtils@@YA_KAEB{S}@Z", "u64", strings(PATHS)),
    case("stristr@ndStringUtils@@YAPEBDPEBD0@Z", "ptr", [
        args(cstr(a), cstr(b)) for a in NAMES for b in ("", "a", "BC", "bc", "tga", "aab", "zz", "file.tga.x")]),
    {**case("", "ptr", [args(out(st), string(s), n) for s in PATHS for n in (0, 1, 2, 3) for st in (0, 1)]
            + [args(out(), string(None), 1)]),
     "name": f"??$GetParentDirectory@{S}@ndStringUtils@@YA?A{S}AEBV1@H@Z"},
]
for name in ("tolower", "toupper"):
    for T in "DG":
        CASES.append(case(f"{name}@ndStringUtils@@YA?AV?$ndStringBase@{T}@@AEBV2@@Z", "ptr", [
            args(out(st), string(s, T, refs, extra, st2)) for s in TEXTS + [None] for refs, extra in ((1, 0), (2, 3))
            for st in (0, 1) for st2 in (0, 1)]))
for name in ("Upper", "Lower"):
    CASES.append(case(f"FormatAsHex32{name}@ndStringUtils@@YAXPEADK@Z", "void", [
        args(lambda w: w.alloc(b"\xCD" * 12), v) for v in [0, 0x01234567, 0x89ABCDEF, 0xFFFFFFFF, 0x80000001]
        + [rng.getrandbits(32) for _ in range(30)]]))


def tags(t, *value):
    """source, tag, then the value: found, not found, empty, twice there"""
    return [args(string(a, t, refs, extra), string(b, t), *value)
            for a in ("say {name} and {name}", "{name}", "nothing", "", None) for b in ("{name}", "na", "", None)
            for refs, extra in ((1, 0), (2, 40))]


def swprintf(r):
    r.m.calls.append(("swprintf", r.arg(1), g.wide_text(r, r.arg(2)), r.arg(3) & 0xFFFF))
    r.write(r.arg(0), g.enc(str(r.arg(3) & 0xFFFF) + "\0", "G"))
    return 1


REPLACED = f"@ndStringUtils@@YA_NAEA{W}AEBV1@"
CASES += [
    {**case("", "bool", [i for v in ("X", "", None, "a longer one") for i in tags("D", cstr(v))]),
     "name": f"??$ReplaceTag@PEBD@ndStringUtils@@YA_NAEA{S}AEBV1@PEBD@Z"},
    {**case("", "bool", [i for v in ("X", "", None, "a longer one") for i in tags("G", lambda w, v=v: g.text(w, v, "G"))]),
     "name": f"??$ReplaceTag@PEBG{REPLACED}PEBG@Z"},
    {**case("", "bool", [i for v in ("X", "", None, "a longer one") for refs in (1, 2) for st in (0, 1)
                         for i in tags("G", string(v, "G", refs, 0, st))]),
     "name": f"??$ReplaceTag@{W}{REPLACED}V1@@Z"},
    {**case("", "bool", [i for v in ("X", "", None, "a longer one") for refs in (1, 2) for i in tags("G", string(v, "D", refs))]),
     "name": f"??$ReplaceTag@{S}{REPLACED}{S}@Z"},
    {**case("", "bool", [i for v in (0, 65, 0xFFFF) for i in tags("G", v)]),
     "name": f"??$ReplaceTag@G{REPLACED}G@Z", "fakes": {**g.FAKES, "swprintf": swprintf}},
]
