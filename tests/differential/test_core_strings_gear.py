"""external/gear/string/gearbasicstring.h: Gear::GearBasicString<char> and <unsigned short>"""
import random
import struct

rng = random.Random(11)
NPOS = 2**64 - 1
STACK_AT = 0x104000  # free stack: a string there is a local variable's

IN_FRAME = "?AddressInFrameAlloc@CMemMng@@SA_NPEAX@Z"
# Blocks made by `block` say themselves whether they are in the frame heap: the word after the reference count.
FAKES = {IN_FRAME: lambda r: r.arg(0) != 0 and r.read(r.arg(0) + 4, 1)[0]}
IMPORTS = {"towlower": lambda r: r.arg(0) + 32 if 65 <= r.arg(0) & 0xFFFF <= 90 else r.arg(0) & 0xFFFF,
           "towupper": lambda r: r.arg(0) - 32 if 97 <= r.arg(0) & 0xFFFF <= 122 else r.arg(0) & 0xFFFF}


def enc(s, t):
    return s.encode("latin1") if t == "D" else s.encode("utf-16-le")


def block(w, s, t, refs=1, extra=0, frame=0):
    """A string block, or 0 for None. `extra`: capacity beyond the terminator."""
    if s is None:
        return 0
    n = 1 if t == "D" else 2
    return w.alloc(struct.pack("<iIQQ", refs, frame, len(s), len(s) + 1 + extra) + enc(s, t) + bytes(n * (1 + extra)))


def text(w, s, t):
    return 0 if s is None else w.alloc(enc(s, t) + bytes(2))


def var(w, value, stack=False):
    if not stack:
        return w.alloc(struct.pack("<Q", value))
    w.locals = getattr(w, "locals", STACK_AT) + 8
    w.u64(w.locals, value)
    return w.locals


WORDS = [None, "", "a", "B", "abc", "ABCabc", "xx\xe9\xff\x80", "a.b.c", "ababcabab", "Hello World 09_[]{}@`"]
WORDS += ["".join(rng.choice("abAB.\xc9") for _ in range(rng.randrange(1, 40))) for _ in range(4)]
KINDS = [(1, 0, 0, False), (2, 0, 0, False), (1, 20, 0, False), (3, 5, 1, False), (1, 0, 0, True), (2, 9, 1, True)]
LONG = "0123456789abcdef" * 0x1A00  # over the 0x19000 limit on growth


def on(t, *make, words=WORDS, kinds=KINDS):
    """this = every word in every kind of block; `make` gives the other arguments: values or fn(w, word)."""
    out = []
    for s in words:
        for refs, extra, frame, stack in kinds:
            def setup(w, s=s, refs=refs, extra=extra, frame=frame, stack=stack):
                this = var(w, block(w, s, t, refs, extra, frame), stack)
                return [this, *(m(w, s) if callable(m) else m for m in make)]
            out.append(setup)
    return out


def each(t, values, words=WORDS, kinds=KINDS):
    return [i for v in values for i in on(t, *v, words=words, kinds=kinds)]


def lit(s, t):
    return lambda w, _: text(w, s, t)



FEW = ["", "a", "ababcabab", "Hello World 09_[]{}@`", None]
SOME = [KINDS[0], KINDS[1], KINDS[2], KINDS[5]]


def pairs(t):
    """this and another string: every pair of a few words, the two in each combination of places."""
    out = []
    for a in FEW + ["ababd", "ab"]:
        for b in FEW + ["ababd", "\xe9", "ab"]:
            for sa, sb, fa, fb in ((0, 0, 0, 0), (1, 1, 1, 1), (1, 0, 0, 0), (0, 1, 0, 1), (0, 0, 0, 1), (1, 1, 0, 0)):
                out.append(lambda w, a=a, b=b, sa=sa, sb=sb, fa=fa, fb=fb: [
                    var(w, block(w, a, t, 1 + fb, 0, fa), sa), var(w, block(w, b, t, 1, 3, fb), sb)])

    def same(w):
        v = var(w, block(w, "same", t))
        return [v, v]

    def shared(frame):
        def setup(w):  # one block, whether or not it can stay shared
            b = block(w, "shared", t, 2, 0, frame)
            return [var(w, b), var(w, b)]
        return setup
    return out + [same, shared(0), shared(1)]


def positions(t, words, counts, *rest):
    """(position, count) for erasing and replacing: valid ones, plus counts that run past the end."""
    out = []
    for s in words:
        for pos in sorted({0, 1, len(s) // 2, max(len(s) - 1, 0), len(s)}):
            if pos <= len(s):
                for n in counts:
                    for r in rest or [()]:
                        out += on(t, pos, n, *r, words=[s], kinds=SOME)
    return out



def compares(t):
    out = []
    for a in ("", "a", "abc", "abd", "ab", "\xe9b", "ab\0c"):
        for b in ("", "a", "abc", "abd", "ab", "\x7fb", "ab\0d"):
            out.append(lambda w, a=a, b=b: [0, text(w, a, t), len(a), text(w, b, t), len(b)])
    return out


def finds(t):
    out = []
    for s in ("", "ababcabab", "aaab", "abcab", "x"):
        for sub in ("", "a", "ab", "abc", "cab", "aab", "bab", "zz", "abcaba", "b"):
            for n in {0, len(s), max(len(s) - 1, 0)}:
                out.append(lambda w, s=s, sub=sub, n=n: [0, text(w, s, t), n, text(w, sub, t)])
    return out


def rfinds(t):
    out = []
    for s in ("ababcabab", "aaab", "x", "b\xe9a\xe9"):
        for sub in ("", "a", "ab", "aba", "cab", "\xe9", "zz", "ababcababa", "b"):
            for pos in {0, 1, len(s) // 2, len(s)}:
                for n in {NPOS, len(sub), min(1, len(sub))}:
                    out += on(t, pos, lit(sub, t), n, words=[s], kinds=KINDS[:1])
    return out


def iterators(t):
    out = []
    for s in ("abc", "ababcabab"):
        for a in range(len(s)):
            for b in range(a, len(s) + 1):
                def setup(w, s=s, a=a, b=b):
                    data = block(w, s, t, 1, 4)
                    this, result = var(w, data), w.alloc(8)
                    size = 1 if t == "D" else 2
                    return [this, result, var(w, data + 0x18 + a * size), var(w, data + 0x18 + b * size)]
                out.append(setup)
    return out


def some(inputs, most=450):
    """At most that many, spread over all of them"""
    return inputs if len(inputs) <= most else random.Random(5).sample(inputs, most)


def gear(t, member, ret, inputs, **more):
    """`member`: the decorated name with # where the class goes, $ for the character type"""
    cls = f"?$GearBasicString@{t}V?$TagMarker@$0A@@Gear@@UStringAlloc@?$ndStringBase@{t}@@@Gear@@"
    return {"name": member.replace("#", cls).replace("$c", t), "ret": ret, "inputs": some(inputs), "fakes": FAKES,
            "imports": IMPORTS, **more}


CASES = []
for T in "DG":
    chars = [ord(c) for c in "aA.\xe9"]
    lits = [(lit(s, T),) for s in (None, "", "a", "ababcabab", "long enough to grow the block")]
    CASES += [
        gear(T, "?Length@#QEBA_KXZ", "u64", on(T)),
        gear(T, "?Reserve@#QEAAX_K@Z", "void", each(T, [(0,), (1,), (7,), (30,), (300,)])),
        gear(T, "?ToLower@#QEAAXXZ", "void", on(T)),
        gear(T, "?ToUpper@#QEAAXXZ", "void", on(T)),
        gear(T, "?Swap@#QEAAXAEAV12@@Z", "void", pairs(T)),
        gear(T, "?Replace@#QEAAX_K0PEB$c@Z", "void",
             positions(T, ["", "a", "ababcabab"], [0, 1, 3, 50], *lits)
             + [i for i in each(T, [(12, 2, lit("xyz", T)), (0, 0, 0), (0, 5, lit("q", T))], words=FEW)]),
        gear(T, "?Replace@#QEAAK$c$c_K@Z", "u32",
             each(T, [(a, b, p) for a in chars for b in (0x7A, 0x61) for p in (0, 2, 60)])),
        gear(T, "?InsertFrom@#QEAAXPEB$c_K1@Z", "void",
             each(T, [(lit("new", T), 0, n) for n in (0, 1, 3, NPOS)] + [(lit("", T), 0, NPOS)])
             + [i for s in ("a", "abcdef") for p in range(len(s) + 1) for n in (0, 2, 30, NPOS)
                for i in on(T, lit("0123456789" * 3, T), p, n, words=[s])]),
        gear(T, "?Append@#QEAAX$c@Z", "void", each(T, [(c,) for c in chars])),
        gear(T, "?Compare@#QEBAJ_K0PEB$c@Z", "u32",
             each(T, [(p, n, lit(s, T)) for p in (0, 1) for s, n in (("ab", 2), ("abcabc", 6), ("", 0), ("abab", 3),
                                                                      (None, 0), ("\xff", 1))],
                  words=[w for w in WORDS if w is None or len(w)], kinds=KINDS[:1])),
        gear(T, "?Resize@#QEAAX_K$c@Z", "void", each(T, [(n, 0x2A) for n in (0, 1, 3, 6, 9, 50)])),
        gear(T, "??$AssignFromCharType@$c@#AEAAAEBV01@PEB$c_K@Z", "ptr",
             each(T, [(lit("0123456789", T), n) for n in (0, 1, 3, 10)] + [(0, 0), (0, 5)])),
        gear(T, "??8#QEBA_NAEBV01@@Z", "bool", pairs(T)),
        gear(T, "?Init@#AEAAX_K$c@Z", "void", each(T, [(n, 0x61) for n in (0, 1, 2, 9)], words=[None])),
        gear(T, "?Init@#AEAAX_K0_N$c@Z", "void",
             each(T, [(n, e, b, 0x61) for n in (0, 1, 9) for e in (0, 1, 7) for b in (0, 1)], words=[None])),
        gear(T, "?Duplicate@#AEAAX_K_N@Z", "void",
             each(T, [(n, b) for n in (0, 1, 5, 40) for b in (0, 1)], words=[w for w in WORDS if w is not None])
             + each(T, [(1, 1), (0x20000, 1)], words=[LONG], kinds=KINDS[:2])),
        gear(T, "?Acquire@#AEAAXAEBV12@@Z", "void", pairs(T)),
        gear(T, "?InternalStringCompare@#AEBAJPEB$c_K01@Z", "u32", compares(T)),
        gear(T, "?InternalStringFind@#AEBAPEB$cPEB$c_K0@Z", "u64", finds(T)),
        gear(T, "?InternalGrow@#AEAAX_K@Z", "void", each(T, [(n,) for n in (0, 1, 5, 12, 60)])),
        gear(T, "?Erase@#QEAAAEAV12@_K0@Z", "ptr", positions(T, [s for s in WORDS if s is not None], [0, 1, 4, 99, NPOS])
             + on(T, 0, 1, words=[None])),
    ]

    def inside(w, position, count, extra, t=T):
        data = block(w, "0123456789", t, 1, extra)
        return [var(w, data), data + 0x18 + position * (1 if t == "D" else 2), count]
    CASES.append(gear(T, "?InternalAppend@#AEAAXPEB$c_K@Z", "void",
                      each(T, [(lit("0123456789", T), n) for n in (0, 1, 10)] + [(0, 4)])
                      + [(lambda w, p=p, n=n, e=e, f=inside: f(w, p, n, e))
                         for p in (0, 3, 9) for n in (1, 2) for e in (0, 1, 30)]))

CASES += [
    gear("D", "??0#QEAA@PEBD@Z", "ptr", [(lambda w, s=s: [var(w, 0xCDCD), text(w, s, "D")]) for s in WORDS]),
    gear("D", "??$?0D@#QEAA@PEBD_K@Z", "ptr", [(lambda w, s=s, n=n: [var(w, 0xCDCD), text(w, s, "D"), n])
                                                for s in WORDS if s is not None for n in {0, len(s) // 2, len(s), NPOS}]),
    gear("D", "?Compare@#QEBAJAEBV12@@Z", "u32", pairs("D")),
    gear("D", "??4#QEAAAEAV01@AEBV01@@Z", "ptr", pairs("D")),
    gear("D", "??Y#QEAAAEAV01@PEBD@Z", "ptr", each("D", [(lit(s, "D"),) for s in WORDS[:6]])),
    gear("D", "??$AssignFromCharType@D@#AEAAAEBV01@PEBD@Z", "ptr", each("D", [(lit(s, "D"),) for s in WORDS[:6]])),
    gear("D", "??9#QEBA_NPEBD@Z", "bool", each("D", [(lit(s, "D"),) for s in ("", "a", "abc", "abcd", "ab", "\xe9")])),
    gear("D", "?InternalStringRFind@#AEBAPEBD_KPEBD_K@Z", "u64", rfinds("D")),
    gear("D", "?Begin@#QEAA?AVIterator@12@XZ", "ptr", on("D", lambda w, _: w.alloc(8))),
    gear("D", "?End@#QEAA?AVIterator@12@XZ", "ptr", on("D", lambda w, _: w.alloc(8))),
    gear("G", "??8#QEBA_NPEBG@Z", "bool", each("G", [(lit(s, "G"),) for s in ("", "a", "abc", "abcd", "ab", "\xe9")])),
    gear("G", "?Release@#AEAAXAEAPEAUData@12@@Z", "void",
         on("G", lambda w, _: var(w, block(w, "abc", "G", 1)), kinds=KINDS[:1])
         + on("G", lambda w, _: var(w, block(w, "abc", "G", 2)), kinds=KINDS[:1])),
    gear("G", "?Erase@#QEAA?AVIterator@12@AEAV312@0@Z", "ptr", iterators("G")),
    {"name": "??$StringLength@D@Str@Gear@@YAKPEBD@Z", "ret": "u32", "inputs": [
        (lambda w, s=s, o=o: [w.alloc(b"x" * o + s.encode("latin1") + bytes(8)) + o]) for s in WORDS[1:] for o in range(4)]},
]


def wide_text(r, va):
    out = b""
    while (c := r.m.read(va, 2)) != b"\0\0":
        out, va = out + c, va + 2
    return out.decode("utf-16-le")
