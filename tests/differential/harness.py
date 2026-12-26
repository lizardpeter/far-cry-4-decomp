"""Run an original function and its reconstruction in one emulator, on the same inputs.

The original (sha256 checked against target.toml) and build/<build>/recon.dll are mapped into one Unicorn x64 address
space. A call follows the Win64 convention and runs to a sentinel return address. Imports of both go to the same Python
models; an import without a model fails the call, naming it. The reconstruction's slots are filled from the MAP
(functions, data) and the original's import table.

Both runs start from the same memory: images, heap and stack are put back after each call. Variables src/ defines
stand for the original's: a write to either copy is mirrored to the other and counts as one, and a pointer into the reconstruction (a function, a vtable, a static) equals the original's.

Arguments: an int, ('f', x) for a float, ('d', x) for a double, or bytes, which are placed in memory, passed by
pointer and compared after. A `setup` function gets a World and can build any object graph.
"""
import hashlib
import struct
import sys
import tomllib
from bisect import bisect_right
from pathlib import Path

import pefile
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_64, Uc, UcError
from unicorn import x86_const as X

ROOT = Path(__file__).resolve().parents[2]
pefile.MAX_SYMBOL_NAME_LENGTH = 8192  # template functions' decorated names pass pefile's 512
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv  # noqa: E402
from literals import identifier_offset  # noqa: E402

STACK, STACK_SIZE = 0x100000, 0x100000
STUBS, SENTINEL = 0x600000, 0x5FF000
TEB, TLS = 0x700000, 0x710000
TRAMPOLINES = 0x740000
HEAP, HEAP_SIZE = 0x10000000, 0x1000000
MASK = 0xFFFFFFFFFFFFFFFF
ARGS = (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)
XMM = (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1, X.UC_X86_REG_XMM2, X.UC_X86_REG_XMM3)
SAVED = [getattr(X, f"UC_X86_REG_{r}") for r in ("RBX", "RBP", "RSI", "RDI", "R12", "R13", "R14", "R15",
                                                 *(f"XMM{i}" for i in range(6, 16)))]
SCRATCH = [getattr(X, f"UC_X86_REG_{r}") for r in ("RAX", "RCX", "RDX", "R8", "R9", "R10", "R11",
                                                   *(f"XMM{i}" for i in range(6)))]


class CallFailed(Exception):
    """The call didn't return normally: a fault, a runaway loop, an import without a model, a clobbered register."""


class Regs:
    """What a Python stand-in for a function sees: its arguments and the machine's memory."""

    def __init__(self, m):
        self.m, self.mu = m, m.mu

    def arg(self, i):
        if i < 4:
            return self.mu.reg_read(ARGS[i])
        return self.m.u64(self.mu.reg_read(X.UC_X86_REG_RSP) + 8 + 8 * i)

    def i32(self, i):
        v = self.arg(i) & 0xFFFFFFFF
        return v - (1 << 32) if v >> 31 else v

    def f32(self, i):
        raw = self.mu.reg_read(XMM[i]) if i < 4 else self.arg(i)
        return struct.unpack("<f", struct.pack("<I", raw & 0xFFFFFFFF))[0]

    def f64(self, i):
        raw = self.mu.reg_read(XMM[i]) if i < 4 else self.arg(i)
        return struct.unpack("<d", struct.pack("<Q", raw & MASK))[0]

    def cstr(self, i):
        return self.m.cstr(self.arg(i))

    def read(self, va, n):
        return self.m.read(va, n)

    def write(self, va, data):
        self.m.write(va, bytes(data))

    def alloc(self, n):
        return self.m.alloc(n)


def _cmp(a, b):
    return (0 if a == b else -1 if a < b else 1) & MASK


def _memcpy(r):
    r.write(r.arg(0), r.read(r.arg(1), r.arg(2)))
    return r.arg(0)


def _memset(r):
    r.write(r.arg(0), bytes([r.arg(1) & 0xFF]) * r.arg(2))
    return r.arg(0)


def _find(r, rev=False):
    s, c = r.cstr(0) + b"\0", bytes([r.arg(1) & 0xFF])
    i = s.rfind(c) if rev else s.find(c)
    return r.arg(0) + i if i >= 0 else 0


def _strstr(r):
    i = r.cstr(0).find(r.cstr(1))
    return r.arg(0) + i if i >= 0 else 0


def _ui64toa(r):
    v, radix, out = r.arg(0), r.arg(2) & 0xFFFFFFFF, ""
    while v or not out:
        v, d = divmod(v, radix)
        out = "0123456789abcdefghijklmnopqrstuvwxyz"[d] + out
    r.write(r.arg(1), out.encode() + b"\0")
    return r.arg(1)


def _double(fn):
    return lambda r: ("d", fn(*(r.f64(i) for i in range(fn.__code__.co_argcount))))


def _float(fn):
    return lambda r: ("f", fn(*(r.f32(i) for i in range(fn.__code__.co_argcount))))


import math  # noqa: E402

# MSVCR100, C locale. The math functions are the host's: both sides call the same one, so what is compared is the
# arguments and the use of the result.
MODELS = {
    "tolower": lambda r: r.arg(0) & 0xFFFFFFFF if not 0x41 <= (r.arg(0) & 0xFFFFFFFF) <= 0x5A else r.arg(0) + 32,
    "toupper": lambda r: r.arg(0) & 0xFFFFFFFF if not 0x61 <= (r.arg(0) & 0xFFFFFFFF) <= 0x7A else r.arg(0) - 32,
    "memcpy": _memcpy, "memmove": _memcpy, "memset": _memset,
    "memcmp": lambda r: _cmp(r.read(r.arg(0), r.arg(2)), r.read(r.arg(1), r.arg(2))),
    "strlen": lambda r: len(r.cstr(0)),
    "strcmp": lambda r: _cmp(r.cstr(0), r.cstr(1)),
    "strncmp": lambda r: _cmp(r.cstr(0)[:r.arg(2)], r.cstr(1)[:r.arg(2)]),
    "_stricmp": lambda r: _cmp(r.cstr(0).lower(), r.cstr(1).lower()),
    "_strnicmp": lambda r: _cmp(r.cstr(0)[:r.arg(2)].lower(), r.cstr(1)[:r.arg(2)].lower()),
    "_ui64toa": _ui64toa,
    "strchr": _find, "strrchr": lambda r: _find(r, True), "strstr": _strstr,
    "sin": _double(lambda x: math.sin(x)), "cos": _double(lambda x: math.cos(x)),
    "tan": _double(lambda x: math.tan(x)), "atan": _double(lambda x: math.atan(x)),
    "exp": _double(lambda x: math.exp(x)),
    "atan2": _double(lambda y, x: math.atan2(y, x)), "floor": _double(lambda x: float(math.floor(x))),
    "ceil": _double(lambda x: float(math.ceil(x))),
    "sinf": _float(lambda x: math.sin(x)), "cosf": _float(lambda x: math.cos(x)),
    "tanf": _float(lambda x: math.tan(x)), "atanf": _float(lambda x: math.atan(x)),
    "atan2f": _float(lambda y, x: math.atan2(y, x)), "floorf": _float(lambda x: float(math.floor(x))),
    "ceilf": _float(lambda x: float(math.ceil(x))),
    "EnterCriticalSection": lambda r: 0, "LeaveCriticalSection": lambda r: 0,
    "InitializeCriticalSection": lambda r: 0, "DeleteCriticalSection": lambda r: 0,
    "GetCurrentThreadId": lambda r: 0x1234,
}


def _allocator(kind, count, fn):
    def model(r):
        r.m.calls.append((kind, *(r.arg(i) & 0xFFFFFFFF for i in range(count))))
        return fn(r)
    return model


# The engine's allocator, by its MAP names: a bump allocator, the same for both runs. Which heap, size and alignment were
# asked for is compared. Freed blocks are filled, so using one afterwards shows.
ALLOCATORS = {
    "?NMalloc@CMemMng@@SAPEAXKK@Z": _allocator("NMalloc", 2, lambda r: r.alloc(r.arg(0) & 0xFFFFFFFF)),
    "?FrameAlloc@CMemMng@@SAPEAXI@Z": _allocator("FrameAlloc", 1, lambda r: r.alloc(r.arg(0) & 0xFFFFFFFF)),
    "?FrameFree@CMemMng@@SAXPEAX@Z": _allocator("FrameFree", 0, lambda r: r.m.free(r.arg(0))),
    "?NFree@CMemMng@@SAXPEAX@Z": _allocator("NFree", 0, lambda r: r.m.free(r.arg(0))),
}


class Image:
    def __init__(self, path):
        self.pe = pefile.PE(str(path), fast_load=True, max_symbol_exports=65535)
        self.pe.parse_data_directories([0, 1])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.data = bytes(self.pe.get_memory_mapped_image())
        self.size = (max(self.pe.OPTIONAL_HEADER.SizeOfImage, len(self.data)) + 0xFFF) & ~0xFFF
        self.rdata = next(((x.VirtualAddress, x.VirtualAddress + x.Misc_VirtualSize) for x in self.pe.sections
                           if x.Name.startswith(b".rdata")), (0, 0))
        self.exports = {}
        if hasattr(self.pe, "DIRECTORY_ENTRY_EXPORT"):
            self.exports = {e.name.decode(): self.base + e.address
                            for e in self.pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
        self.imports = {i.address: (i.name.decode() if i.name else f"{d.dll.decode()}#{i.ordinal}")
                        for d in getattr(self.pe, "DIRECTORY_ENTRY_IMPORT", []) for i in d.imports}


class World:
    """Builds the memory one call starts from, the same for both sides. Heap memory is zero until written."""

    def __init__(self, m, ours=False):
        self.m, self.ours = m, ours

    def here(self, name):
        """Like `va`, but in the image under test. For a pointer that the code compares with a global's address or
        subtracts one from: the two copies of a global are at two addresses."""
        return self.m.recon.exports[name] if self.ours and name in self.m.recon.exports else self.va(name)

    def alloc(self, data):
        """A new block holding `data` (bytes) or that many zero bytes; returns its address."""
        data = bytes(data)
        va = self.m.alloc(len(data))
        self.m.write(va, data)
        return va

    def cstr(self, s):
        return self.alloc((s.encode("latin1") if isinstance(s, str) else s) + b"\0")

    def va(self, name):
        """The original's address of a function, vtable (`??_7CFoo@@6B@`) or global."""
        v = self.m.vas[name]
        if len(v) != 1:
            raise KeyError(f"{name} has {len(v)} addresses: use the address")
        return v[0]

    def string(self, s):
        """An ndStringBase<char>'s one pointer: a string block holding `s` with one reference, or 0 for None."""
        if s is None:
            return 0
        s = s.encode("latin1") if isinstance(s, str) else s
        return self.alloc(struct.pack("<QQQ", 1, len(s), len(s) + 1) + s + b"\0")

    def vector(self, items, capacity=None):
        """An ndVector's 16 bytes, over a new buffer holding `items` (each the bytes of one element)."""
        n = len(items) if capacity is None else capacity
        size = len(items[0]) if items else 8
        data = self.alloc(b"".join(items) + bytes(size * (n - len(items)))) if n else 0
        return struct.pack("<QII", data, len(items), n << 6)

    def write(self, va, data):
        """Any memory. A global both images have is written in both."""
        self.m.write(va, bytes(data))

    def u8(self, va, v):
        self.write(va, bytes([v & 0xFF]))

    def u16(self, va, v):
        self.write(va, struct.pack("<H", v & 0xFFFF))

    def u32(self, va, v):
        self.write(va, struct.pack("<I", v & 0xFFFFFFFF))

    def u64(self, va, v):
        self.write(va, struct.pack("<Q", v & MASK))

    def f32(self, va, x):
        self.write(va, struct.pack("<f", x))

    def read(self, va, n):
        return self.m.read(va, n)


class Machine:
    def __init__(self, build, originals, enhanced=False, *, enhanced_dir="enhanced"):
        """`enhanced`: the DLL of tools/build_enhanced.py in place of the reconstruction."""
        spec = next(b for b in tomllib.loads((ROOT / "target.toml").read_text())["build"] if b["id"] == build)
        exe = Path(originals) / f"{build}.exe"
        if hashlib.sha256(exe.read_bytes()).hexdigest() != spec["exe"]["sha256"]:
            sys.exit(f"{exe} is not the original in target.toml")
        out = ROOT / "build" / build / (enhanced_dir if enhanced else ".")
        self.original, self.recon = Image(exe), Image(out / ("XINPUT9_1_0.dll" if enhanced else "recon.dll"))
        if enhanced:  # its slots hold the original's addresses already
            self.recon.exports = {r["name"]: int(r["va"], 16) for r in read_tsv(out / "symbols.tsv")}
            redirects = list(read_tsv(out / "redirects.tsv"))
        self.vas = {}
        for r in read_tsv(ROOT / "analysis" / build / "map" / "publics.tsv"):
            self.vas.setdefault(r["name"], []).append(int(r["va"], 16))
        # libraries built without string pooling have their own copies of a text, which the MAP calls $SG<n>
        self.copies = {v[0] for n, v in self.vas.items() if n.startswith("$SG")}
        if not enhanced:  # a library's names that the MAP has more than once (tools/external.py)
            for r in read_tsv(out / "defined.tsv"):
                if r["va"] and r["name"] not in self.vas:
                    self.vas[r["name"]] = [int(r["va"], 16)]
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_64)
        for img in (self.original, self.recon):
            mu.mem_map(img.base, img.size)
            mu.mem_write(img.base, img.data)
        for va, size in ((STACK, STACK_SIZE), (HEAP, HEAP_SIZE), (SENTINEL, 0x1000), (TEB, 0x20000)):
            mu.mem_map(va, size)
        # thread block: self pointer, PEB, TLS array whose slot 0 is the original's zeroed template
        mu.mem_write(TEB + 8, struct.pack("<QQ", STACK + STACK_SIZE, STACK))
        mu.mem_write(TEB + 0x30, struct.pack("<Q", TEB))
        mu.mem_write(TEB + 0x48, struct.pack("<Q", 0x1234))
        mu.mem_write(TEB + 0x58, struct.pack("<Q", TLS))
        mu.mem_write(TLS, struct.pack("<Q", TLS + 0x1000))
        mu.reg_write(X.UC_X86_REG_GS_BASE, TEB)
        names = sorted(set(self.original.imports.values()) | set(self.recon.imports.values()))
        mu.mem_map(STUBS, (16 * len(names) + 0xFFF) & ~0xFFF)
        mu.mem_write(STUBS, b"\xC3" * (16 * len(names)))
        at = {n: STUBS + 16 * i for i, n in enumerate(names)}
        self.stubs = {va: n for n, va in at.items()}
        for slot, name in [*self.original.imports.items(), *self.recon.imports.items()]:
            mu.mem_write(slot, struct.pack("<Q", at[name]))
        if enhanced:  # callable originals, as the DLL's loader makes them: the moved start and a jump to the rest
            mu.mem_map(TRAMPOLINES, 0x10000)
            for i, r in enumerate(r for r in redirects if int(r["stolen"])):
                va, n, at_ = int(r["va"], 16), int(r["stolen"]), TRAMPOLINES + 64 * i
                mu.mem_write(at_, self.read(va, n) + b"\xFF\x25\0\0\0\0" + struct.pack("<Q", va + n))
                mu.mem_write(self.recon.exports["__imp_original$" + r["name"]], struct.pack("<Q", at_))
        for r in [] if enhanced else read_tsv(out / "slots.tsv"):
            n = r["name"]
            if r["kind"] == "function":
                slot, target = self.recon.exports["slot$" + n], self.vas[n][0]
            else:
                plain = n.removeprefix("__imp_")
                if r["kind"] == "import" and plain not in at:
                    sys.exit(f"{plain}: neither an import nor a global of {build}")
                slot, target = self.recon.exports[n], at[plain] if r["kind"] == "import" else self.vas[plain][0]
            mu.mem_write(slot, struct.pack("<Q", target))
        # At 18023373C the PC getter uses the suffix of "_CGeometryResource". Only pair
        # this reviewed address if the complete bytes (including terminator) still match.
        self.pooled_names = {b"CGeometryResource": 0x1825F8560} if build == "pc_proto" else {}
        self.literals, self.empty_literal = {}, {"pc_proto": 0x1825B1F12}.get(build)  # ""
        # ours -> the original's, for everything src/ defines that the original has once
        pairs = [(va, self.vas[n][0]) for n, va in self.recon.exports.items() if len(self.vas.get(n, [])) == 1]
        self.set_pairs(pairs)
        mu.hook_add(UC_HOOK_CODE, self._stub, begin=STUBS, end=STUBS + 16 * len(names))
        self.journal, self.problem, self.top, self.freed = [], None, HEAP + 0x100, []
        self.fakes, self.hooks, self.calls, self.dirty, self.sizes = {}, {}, [], HEAP, {}
        for lo, hi in ((self.original.base, self.original.base + self.original.size),
                       (self.recon.base, self.recon.base + self.recon.size), (TLS, TLS + 0xFFFF)):
            mu.hook_add(UC_HOOK_MEM_WRITE, self._write, begin=lo, end=hi - 1)
        mu.hook_add(UC_HOOK_MEM_WRITE, self._heap_write, begin=HEAP, end=HEAP + HEAP_SIZE - 1)
        self.regs = Regs(self)
        self.base_fakes = {self.vas[n][0]: (n, fn) for n, fn in ALLOCATORS.items() if n in self.vas}

    def set_pairs(self, pairs):
        self.pairs = sorted(pairs)
        self.by_original = {o: v for v, o in self.pairs}
        self.pair_keys = [p[0] for p in self.pairs]
        self.all_exports = sorted(self.recon.exports.values())
        self.back = sorted((o, v) for v, o in pairs)
        self.back_keys = [p[0] for p in self.back]

    # --- addresses
    def canon(self, v):
        """An address in the reconstruction as the original's, when it lies in something the original has."""
        if v in self.copies:
            return self.literal(v, self.original) or v
        if not self.recon.base <= v < self.recon.base + self.recon.size:
            return v
        i = bisect_right(self.all_exports, v) - 1
        if i < 0 or self.all_exports[i] != v:
            if (literal := self.literal(v)) is not None:
                return literal
        if i < 0:
            return v
        start = self.all_exports[i]
        j = bisect_right(self.pair_keys, start) - 1
        while j >= 0 and self.pair_keys[j] == start:
            return self.pairs[j][1] + (v - start)
        return v

    def literal(self, v, image=None):
        """The original's (first) address of the string literal at `v` in the reconstruction, or None: neither linker
        names them, and the original mostly keeps one copy of each."""
        if v not in self.literals:
            image = image or self.recon
            data, at, found = image.data, v - image.base, None
            text = data[at:data.find(b"\0", at)]
            if at and (v in self.copies or image.rdata[0] <= at < image.rdata[1]):  # what lies before it needn't be a string
                if not text:
                    found = self.empty_literal if data[at - 1] == 0 else None
                elif all(32 <= c < 127 for c in text):
                    i = self.original.data.find(b"\0" + text + b"\0", self.original.rdata[0])
                    found = self.original.base + i + 1 if i >= 0 else None
                    if found is None:
                        # Some type names immediately follow binary constants, without NUL padding.
                        offset = identifier_offset(self.original.data, self.original.rdata, text)
                        if offset is not None:
                            found = self.original.base + offset
                    if found is None and text in self.pooled_names:
                        address = self.pooled_names[text]
                        if self.original.data.startswith(text + b"\0", address - self.original.base):
                            found = address
            self.literals[v] = found
        return self.literals[v]

    def canon_bytes(self, va, data):
        """Memory with every aligned pointer into the reconstruction turned into the original's, and one that the
        function left to a local of its own (it dangles, and the two stack frames differ) into the same value."""
        top = STACK + STACK_SIZE - 0x2008  # as call() has it
        out = bytearray(data)
        for i in range(-va % 8, len(out) - 7, 8):
            v = struct.unpack_from("<Q", out, i)[0]
            if self.recon.base <= v < self.recon.base + self.recon.size or v in self.copies:
                struct.pack_into("<Q", out, i, self.canon(v))
            elif top - 0x4000 <= v < top + 0x28:  # its home space too
                struct.pack_into("<Q", out, i, top)
        return bytes(out)

    # --- memory
    def read(self, va, n):
        if n > HEAP_SIZE:  # a wild length: it would fault, but not before taking all the memory there is
            raise CallFailed(f"{n:X} bytes read at {va:X}")
        return bytes(self.mu.mem_read(va, n))

    def u64(self, va):
        return struct.unpack("<Q", self.read(va, 8))[0]

    def cstr(self, va):
        out = b""
        while True:
            chunk = self.read(va + len(out), min(64, 0x1000 - ((va + len(out)) & 0xFFF)))
            if b"\0" in chunk:
                return out + chunk[:chunk.index(b"\0")]
            out += chunk

    def wstr(self, va):
        out = b""
        while (c := self.read(va + len(out), 2)) != b"\0\0":
            out += c
        return out.decode("utf-16-le", "surrogatepass")

    def write(self, va, data):
        """A write by Python (a model, a setup): journaled as an emulated one is."""
        if not data:
            return
        if HEAP <= va < HEAP + HEAP_SIZE:
            self.dirty = max(self.dirty, va + len(data))
        elif not STACK <= va < STACK + STACK_SIZE:
            self.journal.append((va, self.read(va, len(data))))
            twin = self.other(va)
            if twin is not None:
                self.journal.append((twin, self.read(twin, len(data))))
                self.mu.mem_write(twin, data)
        self.mu.mem_write(va, data)

    def other(self, va):
        """The other copy of a variable both images have, or None. A write to one is mirrored to the other, so the
        original's code and ours see one state even when they call each other."""
        if self.recon.base <= va < self.recon.base + self.recon.size:
            c = self.canon(va)
            return c if c != va else None
        i = bisect_right(self.back_keys, va) - 1
        if i < 0:
            return None
        start, ours = self.back[i]
        j = bisect_right(self.all_exports, ours)
        end = self.all_exports[j] if j < len(self.all_exports) else self.recon.base + self.recon.size
        return ours + (va - start) if ours + (va - start) < end else None

    def alloc(self, n):
        va = self.top
        self.top = (va + n + 0x2F) & ~0xF
        if self.top > HEAP + HEAP_SIZE:
            raise CallFailed("out of heap")
        self.dirty = max(self.dirty, self.top)
        self.sizes[va] = n
        return va

    def free(self, va):
        if va:
            if va not in self.sizes:
                self.problem = f"free of {va:X}, which wasn't allocated"
                self.mu.emu_stop()
                return 0
            self.write(va, b"\xDD" * self.sizes.pop(va))
        return 0

    def _write(self, mu, access, address, size, value, _):
        self.journal.append((address, bytes(mu.mem_read(address, size))))  # the old bytes: the hook runs first
        twin = self.other(address)
        if twin is not None:
            self.journal.append((twin, bytes(mu.mem_read(twin, size))))
            mu.mem_write(twin, (value & ((1 << 8 * size) - 1)).to_bytes(size, "little"))

    def _heap_write(self, mu, access, address, size, value, _):
        self.dirty = max(self.dirty, address + size)

    def reset(self):
        """Everything as it was before the call."""
        for a, old in reversed(self.journal):
            self.mu.mem_write(a, old)
        if self.dirty > HEAP:
            self.mu.mem_write(HEAP, bytes(min(self.dirty, HEAP + HEAP_SIZE) - HEAP))
        self.journal, self.top, self.sizes, self.dirty, self.calls = [], HEAP + 0x100, {}, HEAP, []

    # --- calls
    def _return(self, mu, result):
        for r in SCRATCH[1:]:  # volatile registers don't survive a call
            mu.reg_write(r, 0xDEAD)
        if isinstance(result, tuple):
            raw = struct.pack("<f", result[1]) if result[0] == "f" else struct.pack("<d", result[1])
            mu.reg_write(XMM[0], int.from_bytes(raw, "little"))
        mu.reg_write(X.UC_X86_REG_RAX, 0 if isinstance(result, tuple) or result is None else result & MASK)

    def _stub(self, mu, address, size, _):
        name = self.stubs.get(address)
        fn = self.imports.get(name) or MODELS.get(name)
        if fn is None:
            self.problem = f"import without a model: {name}"
            mu.emu_stop()
            return
        try:
            self._return(mu, fn(self.regs))
        except (UcError, CallFailed) as e:
            self.problem = f"{name}: {e}"
            mu.emu_stop()

    def _fake(self, mu, address, size, _):
        entry = self.fakes.get(address)
        if entry is None:
            return
        name, fn = entry
        try:
            result = fn(self.regs)
        except (UcError, CallFailed) as e:
            self.problem = f"{name}: {e}"
            mu.emu_stop()
            return
        if result is NotImplemented:  # observed only: go on into the function
            return
        rsp = mu.reg_read(X.UC_X86_REG_RSP)
        ret = self.u64(rsp)
        self._return(mu, result)
        mu.reg_write(X.UC_X86_REG_RSP, rsp + 8)
        mu.reg_write(X.UC_X86_REG_RIP, ret)

    def use(self, fakes=None, observe=None, imports=None, real=()):
        """Stand-ins for this case, by the original's name or address, for both sides alike. `fakes`: {name: fn(regs) ->
        result}. `observe`: {name: number of integer arguments}: the calls and those arguments are compared.
        `imports`: {import name: fn(regs)}. `real`: names of ALLOCATORS to run as they are."""
        addr = lambda n: n if isinstance(n, int) else self.vas[n][0]
        self.fakes = {a: v for a, v in self.base_fakes.items() if v[0] not in real}
        for n, fn in (fakes or {}).items():
            self.fakes[addr(n)] = (n, fn)
        for n, count in (observe or {}).items():
            inner = self.fakes.get(addr(n))

            def seen(r, n=n, count=count, inner=inner):
                self.calls.append((n, *(self.canon(r.arg(i)) for i in range(count))))
                return inner[1](r) if inner else NotImplemented
            self.fakes[addr(n)] = (n, seen)
        ours = self.by_original
        for a in list(self.fakes):
            if a in ours:
                self.fakes[ours[a]] = self.fakes[a]
        self.imports = imports or {}
        for a in self.fakes:
            if a not in self.hooks:
                self.hooks[a] = self.mu.hook_add(UC_HOOK_CODE, self._fake, begin=a, end=a)

    def call(self, va, args, ret):
        """Run one function from the state set up so far. Returns the result; effects stay until reset()."""
        mu = self.mu
        values = []
        for a in args:
            if isinstance(a, bytes):
                p = self.alloc(len(a))
                self.write(p, a)
                values.append(p)
            elif isinstance(a, tuple):
                raw = struct.pack("<f", a[1]) if a[0] == "f" else struct.pack("<d", a[1])
                values.append((int.from_bytes(raw, "little"),))
            else:
                values.append(a & MASK)
        mu.mem_write(STACK, b"\xCC" * 0x1000)
        mu.mem_write(STACK + STACK_SIZE - 0x4000, b"\xCC" * 0x4000)
        for r in SCRATCH:
            mu.reg_write(r, 0xDEAD)
        saved = [0x1111 * (i + 1) for i in range(len(SAVED))]
        for r, v in zip(SAVED, saved):
            mu.reg_write(r, v)
        mu.reg_write(X.UC_X86_REG_MXCSR, 0x1F80)
        rsp = STACK + STACK_SIZE - 0x2008  # RSP % 16 == 8 at entry
        for i, v in enumerate(values):
            if i >= 4:
                mu.mem_write(rsp + 0x28 + 8 * (i - 4), struct.pack("<Q", v[0] if isinstance(v, tuple) else v))
            elif isinstance(v, tuple):
                mu.reg_write(XMM[i], v[0])
            else:
                mu.reg_write(ARGS[i], v)
        mu.mem_write(rsp, struct.pack("<Q", SENTINEL))
        mu.reg_write(X.UC_X86_REG_RSP, rsp)
        self.problem = None
        try:
            mu.emu_start(va, SENTINEL, count=20_000_000)
        except UcError as e:
            self.problem = self.problem or f"{e} at {mu.reg_read(X.UC_X86_REG_RIP):X}"
        if not self.problem and mu.reg_read(X.UC_X86_REG_RIP) != SENTINEL:
            self.problem = "did not return"
        if not self.problem and [mu.reg_read(r) for r in SAVED] != saved:
            self.problem = "a callee-saved register changed"
        if self.problem:
            raise CallFailed(f"{va:X}: {self.problem}")
        rax, xmm = mu.reg_read(X.UC_X86_REG_RAX), mu.reg_read(XMM[0])
        if ret == "cstr":  # compare literal bytes even if a linker pooled suffixes or kept several copies
            return self.cstr(rax) if rax else None
        if ret == "wstr":  # the text a wide string pointer returns, for literals: their addresses differ
            return self.wstr(rax)
        return {"void": None, "u8": rax & 0xFF, "bool": rax & 0xFF, "u16": rax & 0xFFFF, "u32": rax & 0xFFFFFFFF,
                "u64": rax, "ptr": self.canon(rax), "float": xmm & 0xFFFFFFFF, "double": xmm & MASK}[ret]

    def effects(self, *, raw_heap=False):
        """What the call left behind, comparable between the two sides: {address: new bytes} of the images (by the
        original's addresses), the heap, and the observed calls. raw_heap postpones pointer normalization until comparison."""
        first = {}
        for a, old in self.journal:
            for i, b in enumerate(old):
                first.setdefault(a + i, b)
        image = {}
        for a in sorted(first):
            c = self.canon(a)
            base = c & ~7
            if base not in image:
                image[base] = self.canon_bytes(base, self.read(a - (c - base), 8))
        changed = {}
        for a in first:
            c = self.canon(a)
            new = image[c & ~7][c & 7]
            if new != first[a]:
                changed[c] = new
        heap = self.read(HEAP, self.dirty - HEAP)
        return changed, heap if raw_heap else self.canon_bytes(HEAP, heap), list(self.calls)
