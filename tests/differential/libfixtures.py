"""For the tests of the open-source libraries (src/external): the C runtime they use, and real states to start from.

A library's inner functions need the state its outer ones build. `Scene` is a run of the original's own functions on real
data. `at(scene, function, n, kinds)` is an input for a case: one of the calls that the scene made of the function.
Both sides do that call, from the memory and with the arguments it had.
"""
import math
import re
import struct
import zlib
from pathlib import Path

from harness import ARGS, HEAP, MASK, SAVED, SENTINEL, STACK, STACK_SIZE, XMM, CallFailed, _allocator
from tables import read_tsv
from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X


# --- the C runtime
def format_c(m, fmt, args):
    """printf's text. `args` yields each argument's 8 raw bytes as an int."""
    def one(match):
        flags, width, precision, size, conv = match.groups()
        if conv == "%":
            return "%"
        width = str(next(args) & 0xFFFFFFFF) if width == "*" else width
        precision = "." + str(next(args) & 0xFFFFFFFF) if precision == ".*" else precision or ""
        v = next(args)
        bits = 64 if size in ("ll", "I64") else 32
        if conv in "di":
            v &= (1 << bits) - 1
            v -= (v >> (bits - 1)) << bits
        elif conv in "uxXo":
            v, conv = v & ((1 << bits) - 1), "d" if conv == "u" else conv
        elif conv in "feEgG":
            v = struct.unpack("<d", struct.pack("<Q", v & MASK))[0]
        elif conv == "s":
            v = (m.cstr(v) if v else b"(null)").decode("latin1")
        elif conv == "c":
            v = chr(v & 0xFF)
        elif conv == "p":
            v, conv, width, flags = m.canon(v), "X", "16", "0"
        text = f"%{flags}{width}{precision}{conv}" % v
        # MSVCR100 writes at least three digits of exponent
        return re.sub(r"([eE][+-])(\d\d)$", r"\g<1>0\2", text) if conv in "eEgG" else text
    return re.sub(r"%([-+ #0]*)(\d+|\*)?(\.\d*|\.\*)?(hh|h|ll|l|I64|L)?([a-zA-Z%])",
                  lambda k: one(_Groups(k)), fmt.decode("latin1")).encode("latin1")


class _Groups:
    def __init__(self, k):
        self.k = k

    def groups(self):
        return tuple(g or "" for g in self.k.groups())


def _registers(r, first):
    i = first
    while True:
        yield r.arg(i)
        i += 1


def _list(r, va):
    while True:
        yield r.m.u64(va)
        va += 8


def _sprintf(r):
    text = format_c(r.m, r.cstr(1), _registers(r, 2))
    r.write(r.arg(0), text + b"\0")
    return len(text)


def _vsnprintf(r, args=None):
    text, n = format_c(r.m, r.cstr(2), args or _list(r, r.arg(3))), r.arg(1)
    r.write(r.arg(0), (text + b"\0")[:n])
    return len(text) if len(text) <= n else MASK


def _memory(size):
    """malloc and calloc: none after `short_of_memory`'s count."""
    def model(r):
        limit = next((c[1] for c in r.m.calls if c[0] == "memory for"), None)
        if limit is not None and sum(c[0] in ("malloc", "calloc") for c in r.m.calls) > limit:
            return 0
        return r.alloc(size(r))
    return model


def short_of_memory(setup, n):
    """The same input, with memory for `n` allocations only."""
    def limited(w):
        args = setup(w)
        w.m.calls.append(("memory for", n))
        return args
    return limited


def _realloc(r):
    old, n = r.arg(0), r.arg(1)
    new = r.alloc(n)
    if old:
        r.write(new, r.read(old, min(n, r.m.sizes[old])))
        r.m.free(old)
    return new


def _strncpy(r):
    r.write(r.arg(0), r.cstr(1)[:r.arg(2)].ljust(r.arg(2), b"\0"))
    return r.arg(0)


def _number(r):
    """strtod: (value, how many characters it took)"""
    s = r.cstr(0).decode("latin1")
    k = re.match(r"\s*[-+]?(\d+\.?\d*|\.\d+)([eEdD][-+]?\d+)?", s)
    return (float(k[0].lower().replace("d", "e")), k.end()) if k else (0.0, 0)


def _strtod(r):
    value, n = _number(r)
    if r.arg(1):
        r.write(r.arg(1), struct.pack("<Q", r.arg(0) + n))
    return ("d", value)


def _frexp(r):
    mantissa, exponent = math.frexp(r.f64(0))
    r.write(r.arg(1), struct.pack("<i", exponent))
    return ("d", mantissa)


def _modf(r):
    fraction, whole = math.modf(r.f64(0))
    r.write(r.arg(1), struct.pack("<d", whole))
    return ("d", fraction)


def _pow(r):
    try:
        return ("d", math.pow(r.f64(0), r.f64(1)))
    except (OverflowError, ValueError):
        raise CallFailed("pow out of range") from None


def _setjmp(r):
    """The registers are kept here, not in the buffer: they aren't the same for the two sides."""
    rsp = r.mu.reg_read(X.UC_X86_REG_RSP)
    r.m.__dict__.setdefault("jumps", {})[r.arg(0)] = (rsp, r.m.u64(rsp), [r.mu.reg_read(x) for x in SAVED])
    return 0


def _leave(r, *why):
    """End the case's call here, as a jump or an exception does that its caller would catch. `why` is compared."""
    r.m.calls.append(why)
    rsp = STACK + STACK_SIZE - 0x2008  # as Machine.call has them
    r.mu.mem_write(rsp, struct.pack("<Q", SENTINEL))
    r.mu.reg_write(X.UC_X86_REG_RSP, rsp)
    for i, x in enumerate(SAVED):
        r.mu.reg_write(x, 0x1111 * (i + 1))
    return 0


def _longjmp(r):
    value = r.arg(1) & 0xFFFFFFFF or 1
    if r.arg(0) not in getattr(r.m, "jumps", {}):  # to a caller that a case starting inside a scene hasn't got
        return _leave(r, "longjmp", value)
    rsp, back, registers = r.m.jumps[r.arg(0)]
    r.write(rsp, struct.pack("<Q", back))
    for x, v in zip(SAVED, registers):
        r.mu.reg_write(x, v)
    r.mu.reg_write(X.UC_X86_REG_RSP, rsp)
    return value


FILES = 0x5FF800  # what __iob_func returns; in the sentinel's page, which nothing else uses


def file(w, data=None, room=0):
    """A FILE to read `data` from, or with `room` to write to: its next byte and how many are left."""
    f = w.alloc(16)
    w.write(f, struct.pack("<QQ", w.alloc(data if data is not None else room), len(data) if data is not None else room))
    return f


def _fread(r):
    to, size, count, f = (r.arg(i) for i in range(4))
    at, left = struct.unpack("<QQ", r.read(f, 16))
    count = min(count, left // size) if size else 0
    r.write(to, r.read(at, size * count))
    r.write(f, struct.pack("<QQ", at + size * count, left - size * count))
    return count


def _fwrite(r):
    data, size, count, f = (r.arg(i) for i in range(4))
    at, left = struct.unpack("<QQ", r.read(f, 16))
    count = min(count, left // size) if size else 0
    r.write(at, r.read(data, size * count))
    r.write(f, struct.pack("<QQ", at + size * count, left - size * count))
    return count


def _fprintf(r):
    text = format_c(r.m, r.cstr(1), _registers(r, 2))
    r.m.calls.append(("fprintf", r.arg(0) - FILES, text))
    return len(text)


def _is(test):
    return lambda r: int(0 <= r.i32(0) < 128 and test(chr(r.i32(0))))


CRT = {
    "malloc": _allocator("malloc", 1, _memory(lambda r: r.arg(0))),
    "calloc": _allocator("calloc", 2, _memory(lambda r: r.arg(0) * r.arg(1))),
    "realloc": _allocator("realloc", 2, _realloc),
    "free": _allocator("free", 0, lambda r: r.m.free(r.arg(0))),
    "sprintf": _sprintf, "_vsnprintf": _vsnprintf, "_snprintf": lambda r: _vsnprintf(r, _registers(r, 3)),
    "strncpy": _strncpy, "strtod": _strtod, "atof": lambda r: ("d", _number(r)[0]),
    "frexp": _frexp, "modf": _modf, "pow": _pow, "ldexp": lambda r: ("d", math.ldexp(r.f64(0), r.i32(1))),
    "fmod": lambda r: ("d", math.fmod(r.f64(0), r.f64(1))), "sqrt": lambda r: ("d", math.sqrt(r.f64(0))),
    "log": lambda r: ("d", math.log(r.f64(0))), "log10": lambda r: ("d", math.log10(r.f64(0))),
    "strcoll": lambda r: (r.cstr(0) > r.cstr(1)) - (r.cstr(0) < r.cstr(1)),
    "strcspn": lambda r: len(re.match(b"[^" + re.escape(r.cstr(1)) + b"]*", r.cstr(0), re.S)[0]),
    "strpbrk": lambda r: next((r.arg(0) + i for i, c in enumerate(r.cstr(0)) if c in r.cstr(1)), 0),
    "memchr": lambda r: (r.arg(0) + i if (i := r.read(r.arg(0), r.arg(2)).find(bytes([r.arg(1) & 0xFF]))) >= 0 else 0),
    "__iob_func": lambda r: FILES, "fprintf": _fprintf, "fread": _fread, "fwrite": _fwrite, "fflush": lambda r: 0,
    "_setjmp": _setjmp, "longjmp": _longjmp,
    "_CxxThrowException": lambda r: _leave(r, "throw", r.m.u64(r.arg(0)) & 0xFFFFFFFF),
    "isalnum": _is(str.isalnum), "isalpha": _is(str.isalpha), "isdigit": _is(str.isdigit), "islower": _is(str.islower),
    "isupper": _is(str.isupper), "isspace": _is(lambda c: c in " \t\n\v\f\r"),
    "iscntrl": _is(lambda c: ord(c) < 32 or ord(c) == 127), "isxdigit": _is(lambda c: c in "0123456789abcdefABCDEF"),
    "ispunct": _is(lambda c: 32 < ord(c) < 127 and not c.isalnum()),
}


# --- real states
class Scene:
    """`play(world, call)`: `call(name, args, ret)` runs a function of the original. The scene is played once, and the
    memory and arguments of the calls that cases start from are kept."""

    def __init__(self, play, **use):
        self.play, self.use, self.wanted, self.states, self.name = play, {"imports": CRT, **use}, {}, None, "?"

    def run(self, w, targets, entered):
        """Play it, with `entered(target)` whenever one of the original's functions `targets` is."""
        m, mu = w.m, w.m.mu
        m.reset()
        m.jumps = {}
        hooks = [mu.hook_add(UC_HOOK_CODE, lambda mu, a, size, target: entered(target), t, m.vas[t][0], m.vas[t][0])
                 for t in targets]
        mu.ctl_flush_tb()

        def call(name, args, ret="u64"):
            result = m.call(m.vas[name][0], args, ret)
            if m.calls and m.calls[-1][0] in ("longjmp", "throw"):
                raise CallFailed("ended by " + str(m.calls[-1]))
            return result
        self.failure = None
        try:
            self.play(w, call)
        except CallFailed as e:
            self.failure = str(e)  # what came before it is still good to start from
        finally:
            for h in hooks:
                mu.hook_del(h)
            mu.ctl_flush_tb()
            m.reset()

    def prepare(self, w):
        m, seen, self.states = w.m, {}, {}

        def keep(target):
            n = seen[target] = seen.get(target, -1) + 1
            if n in self.wanted[target]:
                self.states[target, n] = self._state(m)
        now = m.fakes, m.imports
        m.use(**self.use)
        self.run(w, self.wanted, keep)
        m.fakes, m.imports = now

    @staticmethod
    def _state(m):
        rsp = m.mu.reg_read(X.UC_X86_REG_RSP)
        globals_ = {a: m.read(a, len(old)) for a, old in m.journal}
        return ([m.mu.reg_read(r) for r in ARGS], [m.mu.reg_read(r) for r in XMM[:4]], rsp,
                zlib.compress(m.read(rsp, STACK + STACK_SIZE - rsp), 1),
                zlib.compress(m.read(HEAP, m.dirty - HEAP), 1), m.top, dict(m.sizes), globals_)


def at(scene, target, n, kinds):
    """An input: the scene's nth call of `target`, from 0. `kinds`: one letter for each argument: i, f (float),
    d (double), or p for what may point to something on the stack, of which 256 bytes are copied."""
    scene.wanted.setdefault(target, set()).add(n)

    def setup(w):
        if scene.states is None:
            scene.prepare(w)
        if (target, n) not in scene.states:
            raise CallFailed(f"scene {scene.name} has no call {n} ({scene.failure})")
        registers, floats, rsp, below, heap, top, sizes, globals_ = scene.states[target, n]
        w.write(HEAP, zlib.decompress(heap))
        w.m.top, w.m.sizes, w.m.jumps = top, dict(sizes), {}
        for a, data in globals_.items():
            w.write(a, data)
        below, args = zlib.decompress(below), []
        for i, kind in enumerate(kinds):
            v = registers[i] if i < 4 else struct.unpack_from("<Q", below, 8 + 8 * i)[0]
            if kind in "fd":
                raw = struct.pack("<Q", (floats[i] if i < 4 else v) & MASK)
                v = (kind, struct.unpack("<f" if kind == "f" else "<d", raw[:4 if kind == "f" else 8])[0])
            elif kind == "p" and STACK <= v < STACK + STACK_SIZE:
                v = w.alloc(below[v - rsp:][:256])
            args.append(v)
        return args
    return setup


def cases(library, scenes, more={}, short=0, special={}, **options):
    """A case for each function in calls/<library>.tsv, which pick_calls.py writes: the calls to start from. `more`:
    {function: more inputs}. `short`: also with memory for 0 to this many allocations. `special`: {function: {"fakes": ...}} and the like."""
    for name, scene in scenes.items():
        scene.name = name
    made, table = [], Path(__file__).parent / "calls" / f"{library}.tsv"
    for r in read_tsv(table) if table.exists() else []:
        picked = [c.split(":") for c in r["calls"].split()]
        inputs = [at(scenes[s], r["function"], int(n), r["args"]) for s, ns in picked for n in ns.split(",")]
        inputs += [short_of_memory(i, n) for i in inputs for n in range(short)]
        made.append({"name": r["function"], "ret": r["ret"], "imports": CRT, **options, **special.get(r["function"], {}),
                     "inputs": inputs + more.get(r["function"], [])})
    return made
