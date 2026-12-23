"""code/core/strings/valuetostring.h, valuetowstring.h, cmdlineutils.h"""
import importlib.util
import math
import random
import struct
from pathlib import Path

_spec = importlib.util.spec_from_file_location("gear_strings", Path(__file__).with_name("test_core_strings_gear.py"))
g = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(g)

rng = random.Random(33)
S = "V?$ndStringBase@D@@"


def convert(fmt, raw):
    """One value as C would print it"""
    kind = fmt[1:]
    if kind == "g":
        return "%g" % struct.unpack("<d", struct.pack("<Q", raw))[0]
    bits = 64 if "ll" in kind else 32
    raw &= (1 << bits) - 1
    return str(raw - (1 << bits) if kind[-1] == "i" and raw >> (bits - 1) else raw)


def sprintf(r):
    fmt = r.cstr(1).decode()
    text = convert(fmt, r.arg(2))
    r.m.calls.append(("sprintf", fmt, text))
    r.write(r.arg(0), text.encode() + b"\0")
    return len(text)


def swprintf(r):
    fmt = g.wide_text(r, r.arg(2))
    text = convert(fmt, r.arg(3))
    r.m.calls.append(("swprintf", r.arg(1), fmt, text))
    r.write(r.arg(0), g.enc(text + "\0", "G"))
    return len(text)


def sscanf(r):
    s, fmt = r.cstr(0).decode("latin1"), r.cstr(1)
    r.m.calls.append(("sscanf", fmt))
    digits = ""
    for c in s.lstrip(" \t"):
        if not c.isdigit():
            break
        digits += c
    if not digits:
        return 0 if s else -1 & 0xFFFFFFFF
    r.write(r.arg(2), struct.pack("<I", int(digits) & 0xFFFFFFFF))
    return 1


def values(code):
    if code == "M":
        return [("f", x) for x in (0.0, -0.0, 1.0, -1.5, 0.1, 123456.789, 1e-7, 3e30, math.pi)] + [
            ("f", rng.uniform(-1e4, 1e4)) for _ in range(20)]
    bits = {"E": 8, "F": 16, "G": 16, "_K": 64, "_J": 64}.get(code, 32)
    # the bits above the type's are the caller's leftovers
    return [0, 1, (1 << bits) - 1, 1 << (bits - 1), (1 << (bits - 1)) - 1] + [rng.getrandbits(64) for _ in range(20)]


def to(name, t, code):
    return {"name": f"?{name}@ndStringUtils@@YA?AV?$ndStringBase@{t}@@{code}@Z", "ret": "ptr", "imports": {"sprintf": sprintf},
            "fakes": {**g.FAKES, "swprintf": swprintf},
            "inputs": [(lambda w, v=v, st=st: [g.var(w, 0xCDCD, st), v]) for v in values(code) for st in (0, 1)]}


LINES = ["-name value", "-name=value next", '-name "two words" rest', '-name="unclosed', '-name "', "-name", "-name  \t= ",
         "", "other -name 42", "-names 7", "-name 4294967295 x", "-name=12abc", "-name\tx\ty", '-name ""', "-name -5",
         "-other -name=1 -name=2", None]


def line(s, cmd, old):
    def setup(w):
        tval = w.alloc(struct.pack("<Q", g.block(w, old, "D")) if old != 0 else b"\xCD" * 8)
        return [0 if s is None else w.cstr(s), 0 if cmd is None else w.cstr(cmd), tval]
    return setup


CASES = [to("ToString", "D", c) for c in ("E", "F", "G", "H", "I", "J", "K", "_K", "M")]
CASES += [to("ToWString", "G", c) for c in ("E", "F", "H", "I", "J", "K", "_J", "_K", "M")]
CASES += [
    {"name": "??$CmdLineGetParameter@K@ndStringUtils@@YA_NPEBD0AEAK@Z", "ret": "bool", "fakes": g.FAKES,
     "imports": {"sscanf": sscanf}, "inputs": [line(s, c, 0) for s in LINES for c in ("-name", "", "-missing", None)]},
    {"name": f"??$CmdLineGetParameter@{S}@ndStringUtils@@YA_NPEBD0AEA{S}@Z", "ret": "bool", "fakes": g.FAKES,
     "inputs": [line(s, c, o) for s in LINES for c in ("-name", "", "-missing", None) for o in (None, "old")]},
]
