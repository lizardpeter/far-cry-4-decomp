"""code/core/containers/string.h, string.hpp: ndStringBase<char> and <unsigned short>"""
import importlib.util
import struct
from pathlib import Path

_spec = importlib.util.spec_from_file_location("gear_strings", Path(__file__).with_name("test_core_strings_gear.py"))
g = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(g)
NPOS = g.NPOS


def result(stack=False):
    """Where a string returned by value goes: the caller's local variable, or a new block's member"""
    return lambda w, _: g.var(w, 0xCDCDCDCDCDCDCDCD, stack)


def string(t, member, ret, inputs):
    return {"name": member.replace("#", f"?$ndStringBase@{t}@@").replace("$c", t), "ret": ret, "inputs": g.some(inputs),
            "fakes": g.FAKES}


def alloc(name, ret, count):
    """StringAlloc: every combination of addresses on the stack, in the frame heap and elsewhere"""
    def make(places):
        def setup(w):
            where = [g.STACK_AT + 8, w.alloc(struct.pack("<iI", 1, 1)), w.alloc(struct.pack("<iI", 1, 0))]
            return [where[p] for p in places] + ([24] if count == 1 else [])
        return setup
    combos = [()]
    for _ in range(count):
        combos = [c + (p,) for c in combos for p in range(3)]
    fakes = {g.IN_FRAME: lambda r: r.arg(0) != g.STACK_AT + 8 and r.read(r.arg(0) + 4, 1)[0]}
    return {"name": name, "ret": ret, "inputs": [make(c) for c in combos], "fakes": fakes}


CASES = [
    alloc("?StackAlloc@StringAlloc@?$ndStringBase@D@@SAPEAXPEAX_K@Z", "u64", 1),
    alloc("?CanShare@StringAlloc@?$ndStringBase@D@@SA_NPEAX00@Z", "bool", 3),
    string("D", "?Empty@#QEBA_NXZ", "bool", g.on("D")),
    string("D", "?Append@#QEAAXPEBD@Z", "void", g.each("D", [(g.lit(s, "D"),) for s in g.WORDS[:6]])),
    string("D", "?Clear@#QEAAXXZ", "void", g.on("D")),
    string("D", "?FindFirstNotOf@#QEBA_KPEBD_K@Z", "u64",
           g.each("D", [(g.lit(s, "D"), p) for s in ("", "a", "ab", "AaBbCc.", "\xe9x") for p in (0, 1, 5, 100)])),
    string("D", "??8#QEBA_NPEBD@Z", "bool",
           g.each("D", [(g.lit(s, "D"),) for s in ("", "a", "abc", "abcd", "ab", "\xe9", "ABCabc")])),
    string("G", "??0#QEAA@PEBG@Z", "ptr", [(lambda w, s=s: [g.var(w, 0xCDCD), g.text(w, s, "G")]) for s in g.WORDS]),
]
for T in "DG":
    CASES += [
        string(T, "?Length@#QEBAKXZ", "u32", g.on(T)),
        string(T, "?Size@#QEBAKXZ", "u32", g.on(T)),
        string(T, "?c_str@#QEBAPEB$cXZ", "ptr", g.on(T)),
        string(T, "??1#QEAA@XZ", "void", g.on(T)),
        string(T, "?Substr@#QEBA?AV1@_K0@Z", "ptr",
               g.each(T, [(result(st), p, n) for st in (False, True) for p in (0, 1) for n in (0, 1, 3, 200, NPOS)],
                      words=[s for s in g.WORDS if s], kinds=g.SOME)
               + g.each(T, [(result(), 0, 5), (result(), 0, NPOS)], words=[None, ""])),
        string(T, "??H#QEBA?BV0@AEBV0@@Z", "ptr", [
            (lambda w, f=f, st=st: (lambda a, b: [a, result(st)(w, None), b])(*f(w))) for f in g.pairs(T) for st in (0, 1)]),
        string(T, "??H#QEBA?BV0@PEB$c@Z", "ptr",
               g.each(T, [(result(st), g.lit(s, T)) for st in (0, 1) for s in (None, "", "tail", "x" * 60)])),
        string(T, "??4#QEAAAEAV0@PEB$c@Z", "ptr", g.each(T, [(g.lit(s, T),) for s in g.WORDS[:6]])),
        string(T, "??4#QEAAAEAV0@AEBV0@@Z", "ptr", g.pairs(T)),
    ]
