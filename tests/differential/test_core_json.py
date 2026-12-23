"""code/core/json/simplejsonwriter.cpp"""
import random
import struct

rng = random.Random(11)
W = "@CSimpleJSONWriter@@QEAA"


def formatted(r, out, limit=None):
    """sprintf and _snprintf for one %d, %u, %llu, %f or %.Nf."""
    fmt = r.cstr(out + (1 if limit is None else 2))
    k = out + (2 if limit is None else 3)
    text = (fmt.replace(b"%llu", b"%d") % (r.f64(k) if b"f" in fmt.replace(b"%%", b"").replace(b"%df", b"") else
            r.arg(k) if b"ll" in fmt else r.arg(k) & 0xFFFFFFFF if b"%u" in fmt else r.i32(k)))
    r.write(r.arg(out), text + b"\0")
    return len(text)


def strncpy(r):
    n = r.arg(2)
    r.write(r.arg(0), r.cstr(1)[:n].ljust(n, b"\0"))
    return r.arg(0)


def itoa(r):
    r.write(r.arg(1), str(r.i32(0)).encode() + b"\0")
    return r.arg(1)


IMPORTS = {"sprintf": lambda r: formatted(r, 0), "_snprintf": lambda r: formatted(r, 0, 1), "strncpy": strncpy,
           "_itoa": itoa}


def writer(w, left):
    text = w.alloc(b"{" + bytes(200))
    return w.alloc(struct.pack("<QQiI", text, text + 1, left, 0))


def adding(make):
    """A value into a writer with room, exactly enough room, one less, or none."""
    def setup(i, left):
        def build(w):
            rng.seed(i)
            name = "n" * rng.randrange(9)
            return [writer(w, left), w.cstr(name), *make(w)]
        return build
    return [setup(i, left) for i in range(6) for left in (150, *range(3, 26), 0, -5)]


def case(name, ret, inputs):
    return {"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS}


def text(w):
    return [w.cstr("v" * rng.randrange(9))]


def number(bits, signed=False):
    values = lambda: rng.choice((0, 1, 7, rng.getrandbits(bits), (1 << bits) - 1))  # noqa: E731
    return lambda w: [values() - (rng.getrandbits(9) if signed else 0)]


CASES = [
    case("??0CSimpleJSONWriter@@QEAA@PEADI@Z", "ptr", [lambda w: [w.alloc(24), w.alloc(b"\xCD" * 9), 9]]),
    case(f"?Add{W}XPEBD0@Z", "void", adding(text)),
    case(f"?AddJsonFormatedString{W}XPEBD0@Z", "void", adding(text)),
    case(f"?Add{W}XPEBD_N@Z", "void", adding(lambda w: [rng.randrange(2)])),
    case(f"?Add{W}XPEBDH@Z", "void", adding(number(31, True))),
    case(f"?Add{W}XPEBDK@Z", "void", adding(number(32))),
    case(f"?Add{W}XPEBD_K@Z", "void", adding(number(64))),
    case(f"?Add{W}XPEBDMH@Z", "void", adding(lambda w: [("f", rng.uniform(-999, 999)), rng.randrange(5)])),
    case(f"?Add{W}XPEBDAEBV?$ndVec_tpl@M$02@@H@Z", "void",
         adding(lambda w: [w.alloc(struct.pack("<fff", *(rng.uniform(-99, 99) for _ in range(3)))), rng.randrange(4)])),
    case(f"?Finish{W}XXZ", "void", [lambda w: [writer(w, 5)]]),
]
