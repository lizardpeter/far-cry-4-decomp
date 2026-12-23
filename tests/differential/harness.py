"""Run an original function and its reconstruction in one emulator, on the same inputs.

The original (sha256 checked against target.toml) and build/<build>/recon.dll are mapped into one Unicorn x64 address
space. A call follows the Win64 convention and runs to a sentinel return address. Imports of both go to the same Python
models; an import without a model fails the call, naming it. The reconstruction's slots are filled from the MAP
(functions) and the original's import table.

Arguments: an int, ('f', x) for a float, or bytes, which are placed in memory, passed by pointer and read back after.
"""
import hashlib
import struct
import sys
import tomllib
from pathlib import Path

import pefile
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_64, Uc, UcError
from unicorn import x86_const as X

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from tables import read_tsv  # noqa: E402

STACK, STACK_SIZE = 0x100000, 0x100000
HEAP, HEAP_SIZE = 0x300000, 0x200000
STUBS, SENTINEL = 0x600000, 0x5FF000
ARGS = (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)
XMM = (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1, X.UC_X86_REG_XMM2, X.UC_X86_REG_XMM3)
SAVED = [getattr(X, f"UC_X86_REG_{r}") for r in ("RBX", "RBP", "RSI", "RDI", "R12", "R13", "R14", "R15",
                                                 *(f"XMM{i}" for i in range(6, 16)))]
SCRATCH = [getattr(X, f"UC_X86_REG_{r}") for r in ("RAX", "RCX", "RDX", "R8", "R9", "R10", "R11",
                                                   *(f"XMM{i}" for i in range(6)))]


def _tolower(mu):
    """MSVCR100 tolower in the C locale."""
    c = mu.reg_read(ARGS[0]) & 0xFFFFFFFF
    return c + 32 if 0x41 <= c <= 0x5A else c


MODELS = {"tolower": _tolower}


class CallFailed(Exception):
    """The call didn't return normally: a fault, a runaway loop, an import without a model, a clobbered register."""


class Image:
    def __init__(self, path):
        self.pe = pefile.PE(str(path), fast_load=True)
        self.pe.parse_data_directories([0, 1])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.data = bytes(self.pe.get_memory_mapped_image())
        self.size = (max(self.pe.OPTIONAL_HEADER.SizeOfImage, len(self.data)) + 0xFFF) & ~0xFFF
        self.exports = {}
        if hasattr(self.pe, "DIRECTORY_ENTRY_EXPORT"):
            self.exports = {e.name.decode(): self.base + e.address
                            for e in self.pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
        self.imports = {i.address: (i.name.decode() if i.name else f"{d.dll.decode()}#{i.ordinal}")
                        for d in getattr(self.pe, "DIRECTORY_ENTRY_IMPORT", []) for i in d.imports}


class Machine:
    def __init__(self, build, originals):
        spec = next(b for b in tomllib.loads((ROOT / "target.toml").read_text())["build"] if b["id"] == build)
        exe = Path(originals) / f"{build}.exe"
        if hashlib.sha256(exe.read_bytes()).hexdigest() != spec["exe"]["sha256"]:
            sys.exit(f"{exe} is not the original in target.toml")
        self.original, self.recon = Image(exe), Image(ROOT / "build" / build / "recon.dll")
        self.vas = {}
        for r in read_tsv(ROOT / "analysis" / build / "map" / "publics.tsv"):
            self.vas.setdefault(r["name"], []).append(int(r["va"], 16))
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_64)
        for img in (self.original, self.recon):
            mu.mem_map(img.base, img.size)
            mu.mem_write(img.base, img.data)
        mu.mem_map(STACK, STACK_SIZE)
        mu.mem_map(HEAP, HEAP_SIZE)
        mu.mem_map(SENTINEL, 0x1000)
        self.stubs = {}
        names = sorted(set(self.original.imports.values()))
        mu.mem_map(STUBS, (16 * len(names) + 0xFFF) & ~0xFFF)
        mu.mem_write(STUBS, b"\xC3" * (16 * len(names)))
        at = {n: STUBS + 16 * i for i, n in enumerate(names)}
        self.stubs = {va: n for n, va in at.items()}
        for slot, name in self.original.imports.items():
            mu.mem_write(slot, struct.pack("<Q", at[name]))
        for r in read_tsv(ROOT / "build" / build / "slots.tsv"):
            if r["kind"] == "import":
                slot, target = self.recon.exports[r["name"]], at[r["name"].removeprefix("__imp_")]
            else:
                slot, target = self.recon.exports["slot$" + r["name"]], self.vas[r["name"]][0]
            mu.mem_write(slot, struct.pack("<Q", target))
        mu.hook_add(UC_HOOK_CODE, self._stub, begin=STUBS, end=STUBS + 16 * len(names))
        self.writes, self.problem = [], None
        for img in (self.original, self.recon):
            mu.hook_add(UC_HOOK_MEM_WRITE, self._write, begin=img.base, end=img.base + img.size - 1)

    def _stub(self, mu, address, size, _):
        name = self.stubs.get(address)
        if name in MODELS:
            result = MODELS[name](mu)
            for r in SCRATCH[1:]:  # volatile registers don't survive a call
                mu.reg_write(r, 0xDEAD)
            mu.reg_write(X.UC_X86_REG_RAX, result)
        else:
            self.problem = f"import without a model: {name}"
            mu.emu_stop()

    def _write(self, mu, access, address, size, value, _):
        self.writes.append((address, bytes(mu.mem_read(address, size))))  # the old bytes: the hook runs first

    def undo(self):
        """{address: new bytes} of what the last call wrote to the images, which are put back as they were."""
        new = {a: self.read(a, len(old)) for a, old in self.writes}
        for a, old in reversed(self.writes):
            self.mu.mem_write(a, old)
        return new

    def read(self, va, n):
        return bytes(self.mu.mem_read(va, n))

    def call(self, va, args, ret):
        """One call: (result, buffers after it). What it wrote to the images stays until undo()."""
        mu, heap, bufs = self.mu, HEAP + 0x100, []
        mu.mem_write(STACK, b"\xCC" * 0x1000)
        mu.mem_write(STACK + STACK_SIZE - 0x4000, b"\xCC" * 0x4000)
        for r in SCRATCH:
            mu.reg_write(r, 0xDEAD)
        saved = [0x1111 * (i + 1) for i in range(len(SAVED))]
        for r, v in zip(SAVED, saved):
            mu.reg_write(r, v)
        mu.reg_write(X.UC_X86_REG_MXCSR, 0x1F80)
        rsp = STACK + STACK_SIZE - 0x2000 + 8 - 8 * 2
        rsp -= (rsp + 8) % 16  # RSP % 16 == 8 at entry
        for i, a in enumerate(args):
            if isinstance(a, bytes):
                mu.mem_write(heap, a)
                bufs.append((heap, len(a)))
                value, heap = heap, (heap + len(a) + 0x4F) & ~0xF
            elif isinstance(a, tuple):
                value = struct.unpack("<I", struct.pack("<f", a[1]))[0]
            else:
                value = a & 0xFFFFFFFFFFFFFFFF
            if i >= 4:
                mu.mem_write(rsp + 0x28 + 8 * (i - 4), struct.pack("<Q", value))
            elif isinstance(a, tuple):
                mu.reg_write(XMM[i], value)
            else:
                mu.reg_write(ARGS[i], value)
        mu.mem_write(rsp, struct.pack("<Q", SENTINEL))
        mu.reg_write(X.UC_X86_REG_RSP, rsp)
        self.writes, self.problem = [], None
        try:
            mu.emu_start(va, SENTINEL, count=5_000_000)
        except UcError as e:
            self.problem = f"{e} at {mu.reg_read(X.UC_X86_REG_RIP):X}"
        if not self.problem and mu.reg_read(X.UC_X86_REG_RIP) != SENTINEL:
            self.problem = "did not return"
        if not self.problem and [mu.reg_read(r) for r in SAVED] != saved:
            self.problem = "a callee-saved register changed"
        if self.problem:
            raise CallFailed(f"{va:X}: {self.problem}")
        rax, xmm = mu.reg_read(X.UC_X86_REG_RAX), mu.reg_read(XMM[0])
        result = {"void": None, "u32": rax & 0xFFFFFFFF, "u64": rax, "bool": rax & 0xFF, "float": xmm & 0xFFFFFFFF}[ret]
        return result, [self.read(b, n) for b, n in bufs]
