"""code/core/strings: valuetostring.h and valuefromstring.h for vectors, angles, matrices, colours and containers; the splitting in
code/core/containers/stringutils.h"""
import random
import re
import struct

CASES = []
rng = random.Random(5)
S, W = "V?$ndStringBase@D@@", "V?$ndStringBase@G@@"
T = "VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
SPEC = re.compile(rb"%(ll|l)?([giu])")


def sprintf(r):
    fmt, at = r.cstr(1), 2

    def one(m):
        nonlocal at
        raw = r.arg(at)
        at += 1
        if m[2] == b"g":
            return b"%g" % struct.unpack("<d", struct.pack("<Q", raw))[0]
        bits = 64 if m[1] == b"ll" else 32
        raw &= (1 << bits) - 1
        return b"%d" % (raw - (1 << bits) if m[2] == b"i" and raw >> bits - 1 else raw)
    text = SPEC.sub(one, fmt)
    r.m.calls.append(("sprintf", fmt, text))
    r.write(r.arg(0), text + b"\0")
    return len(text)


def sscanf(r):
    """What scanf does with these formats: a number may have white space in front, white space matches any."""
    text, fmt, at, done = r.cstr(0), r.cstr(1), 2, 0
    r.m.calls.append(("sscanf", fmt))
    while fmt:
        if m := SPEC.match(fmt):
            text = text.lstrip()
            number = re.match(rb"[+-]?(\d+(\.\d*)?|\.\d+)(e[+-]?\d+)?" if m[2] == b"g" else rb"[+-]?(0x[0-9a-f]+|\d+)", text)
            if not number:
                return done if done or text else 2**32 - 1
            if m[2] == b"g":
                value = struct.pack("<f", float(number[0]))
            else:
                value = (int(number[0], 0 if m[2] == b"i" and b"0x" in number[0] else 10) & 2**64 - 1).to_bytes(8, "little")
            r.write(r.arg(at), value[:8 if m[1] == b"ll" else 4])
            at, done, text, fmt = at + 1, done + 1, text[number.end():], fmt[m.end():]
        elif fmt[:1].isspace():
            text, fmt = text.lstrip(), fmt[1:]
        elif text[:1] == fmt[:1]:
            text, fmt = text[1:], fmt[1:]
        else:
            return done if done or text else 2**32 - 1
    return done


def powf(r):
    x, y = r.f32(0), r.f32(1)
    r.m.calls.append(("powf", x, y))
    return "f", x * y + 0.5  # any function of both


IMPORTS = {"sprintf": sprintf, "sscanf": sscanf, "strncmp": lambda r: 0 if r.cstr(0)[:r.arg(2)] == r.cstr(1)[:r.arg(2)] else 1}


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS, **more})


def floats(n):
    return [struct.pack(f"<{n}f", *(rng.choice((0.0, -1.5, 1e-7, 123456.789, rng.uniform(-400, 400))) for _ in range(n))) for _ in range(12)]


def integers(n):
    return [struct.pack(f"<{n}i", *(rng.choice((0, -1, 2**31 - 1, -2**31, rng.randrange(-999, 999))) for _ in range(n))) for _ in range(12)]


def aligned(w, data, align=16):
    p = w.alloc(data + bytes(16))
    assert p % align == 0
    return p


for code, values in (("AEBV?$ndVec_tpl@M$01@@", floats(2)), ("AEBV?$ndVec_tpl@M$02@@", floats(3)), ("AEBV?$ndVec_tpl@M$03@@", floats(4)),
                     ("AEBV?$ndVec_tpl@H$03@@", integers(4)), ("AEBV?$Quaternion4@M@Gear@@", floats(4)), ("AEBV?$ndAngle3@M@@", floats(3)),
                     ("AEBV?$ndAngle@M@@", floats(1)), ("AEBVCAABBox@@", floats(6)), ("AEBVCAABBox2D@@", floats(4)),
                     ("AEBU?$Matrix44_tpl@M@@", floats(16))):
    case(f"?ToString@ndStringUtils@@YA?A{S}{code}@Z", "ptr",
         [(lambda w, v=v: [w.alloc(b"\xCD" * 8), aligned(w, v)]) for v in values])
TEXTS = {4: [b"1,2,3,4", b"1.5,-2,3e2,.25", b"1,2,3", b" 7, 8, 9 ,1", b"1,2", b"", b"x", b"1,2,3,x", b"1;2;3;4", b"0x10,2,3,4"],
         3: [b"1,2,3", b"90,-180,45.5", b"1,2", b"", b"1,2,3,4"], 16: [b",".join(b"%d" % (i * i) for i in range(n)) for n in (16, 15, 17, 1, 0)]}
for code, n in (("AEAV?$ndVec_tpl@M$03@@", 4), ("AEAV?$ndVec_tpl@H$03@@", 4), ("AEAV?$ndAngle3@M@@", 3), ("AEAU?$Matrix44_tpl@M@@", 16)):
    case(f"?FromString@ndStringUtils@@YA_NPEBD{code}@Z", "bool",
         [(lambda w, t=t: [w.cstr(t), aligned(w, b"\xCD" * 64)]) for t in TEXTS[n]])
for n in (3, 4):
    case(f"??$FromString@V?$ndVec_tpl@M$0{n - 1}@@@ndStringUtils@@YA_NPEBDAEAV?$ndColor@V?$ndVec_tpl@M$0{n - 1}@@@@@Z", "bool",
         [(lambda w, t=t: [w.cstr(t), aligned(w, b"\xCD" * 64)]) for t in TEXTS[n]], fakes={"powf": powf})


# --- containers
ITEMS = {"E": ("<B", [0, 7, 255]), "C": ("<b", [0, -7, 127, -128]), "G": ("<H", [0, 9, 65535]), "F": ("<h", [1, -9, -32768]),
         "H": ("<i", [1, -9, -2**31]), "K": ("<I", [1, 9, 2**32 - 1]), "_K": ("<Q", [1, 9, 2**64 - 1]), "M": ("<f", [1.5, -2.25, 1e9]),
         "V?$ndVec_tpl@M$01@@": ("<2f", [(1.5, 2), (-3, 4e5)]), "V?$ndVec_tpl@H$01@@": ("<2i", [(1, 2), (-3, 4)]),
         "V?$ndVec_tpl@M$02@@": ("<3f", [(1.5, 2, 3), (-3, 4e5, 1)]), "V?$ndVec_tpl@H$02@@": ("<3i", [(1, 2, 3), (-3, 4, 5)])}


def packed(form, v):
    return struct.pack(form, *(v if isinstance(v, tuple) else (v,)))


def text_of(values, count=None, end=b";"):
    items = [b",".join(b"%g" % x for x in v) if isinstance(v, tuple) else b"%d" % v if isinstance(v, int) else b"%g" % v for v in values]
    return b"Count(%d) " % (len(values) if count is None else count) + b";".join(items) + end


def reads(values):
    return [text_of(values), text_of(values, end=b""), text_of(values, count=1), text_of(values, count=40), text_of(values, count=0),
            text_of([]), text_of([], count=3), b"", b"count(1) 1;", b"Count 1", b"Count(x) 1;", b"Count(2) 1;x;", text_of(values) + b"junk",
            b"Count(3)" + text_of(values)[9:], text_of(values)[:-3] + b";;"]


for code, (form, values) in ITEMS.items():
    vector = f"V?$ndVector@{code}{T}"
    case(f"??$ContainerToString@{vector}@ndStringUtils@@YA?A{S}AEB{vector}@Z", "ptr",
         [(lambda w, n=n, f=form, v=values: [w.alloc(b"\xCD" * 8), w.alloc(w.vector([packed(f, x) for x in (v * 9)[:n]]))]) for n in (0, 1, 2, 3, 20)])
    case(f"??$ContainerFromString@{vector}{code}@ndStringUtils@@YA_NPEBDAEA{vector}AEB{code}@Z", "bool",
         [(lambda w, t=t, f=form, v=values, old=old: [w.cstr(t), w.alloc(w.vector([packed(f, v[0])] * old) if old else bytes(16)), 0])
          for t in reads(values) for old in (0, 2)])


# --- splitting
def wide(w, s):
    if not s:
        return 0
    return w.alloc(struct.pack("<QQQ", 1, len(s), len(s) + 1) + s.decode("latin1").encode("utf-16-le") + b"\0\0")


SPLITS = [(a, b) for a in (b"", b"one", b"a,b,c", b",a,,b,", b"a, b, c", b",", b", ", b"aXbXcX" * 5) for b in (b",", b", ", b"X", b"none")]
for string, make in ((S, lambda w, s: w.string(s) if s else 0), (W, wide)):
    vector = f"V?$ndVector@{string}{T}"
    case(f"??$SplitIntoArray@{vector}@ndStringUtils@@YAXAEB{string}0AEA{vector}@Z", "void",
         [(lambda w, a=a, b=b, old=old, make=make: [w.alloc(struct.pack("<Q", make(w, a))), w.alloc(struct.pack("<Q", make(w, b))),
                                                    w.alloc(w.vector([struct.pack("<Q", make(w, b"old"))] * old) if old else bytes(16))])
          for a, b in SPLITS for old in (0, 1)])
