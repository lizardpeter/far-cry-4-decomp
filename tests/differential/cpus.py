"""Computers for the tests: what CPUID, the affinity calls and GetLogicalProcessorInformationEx say on each.

`Computer.models()` are stand-ins for the Windows functions, `install(m, computer)` makes the emulator's CPUID answer as
the processor the emulated thread runs on. Real numbers: APIC ids leave gaps where a real processor does (hybrid cores
without SMT keep the second id free, core counts are rounded up to powers of two).
"""
import struct

from unicorn import UC_HOOK_INSN
from unicorn import x86_const as X


class Processor:
    def __init__(self, core, package, apic, kind, l3, group, number):
        self.core, self.package, self.apic, self.kind, self.l3 = core, package, apic, kind, l3
        self.group, self.number = group, number


class Computer:
    def __init__(self, name, vendor, clusters, smt_bits=1, core_bits=None, group_size=64, affinity=None, hyper_threading=1,
                 leaf4_cores=None, packages=1):
        """`clusters`: for each L3 cache a list of (cores, threads each, efficiency class); the class is 1 for the
        performance cores of a hybrid processor, else 0. `affinity`: the process's mask, else every processor of
        its group."""
        self.name, self.vendor, self.processors = name, vendor, []
        core = apic = 0
        per_package = sum(c for cluster in clusters for c, _, _ in cluster)
        self.core_bits = core_bits if core_bits is not None else max(1, (per_package - 1).bit_length())
        for package in range(packages):
            apic = package << (self.core_bits + smt_bits)
            for l3, cluster in enumerate(clusters):
                for cores, threads, kind in cluster:
                    for _ in range(cores):
                        for t in range(threads):
                            n = len(self.processors)
                            self.processors.append(Processor(core, package, apic + t, kind, (package, l3),
                                                             n // group_size, n % group_size))
                        core += 1
                        apic += 1 << smt_bits
        self.smt_bits, self.hyper_threading = smt_bits, hyper_threading
        self.cores = core
        self.packages = packages
        self.groups = self.processors[-1].group + 1
        self.leaf4_cores = leaf4_cores or 1 << self.core_bits
        self.system = sum(1 << p.number for p in self.processors if p.group == 0)
        self.process = affinity if affinity is not None else self.system
        self.start()

    def start(self):
        self.thread, self.current = self.process, self.processors[0]
        self.process_now = self.process
        self.place(self.process)

    def place(self, mask):
        if not mask >> self.current.number & 1:
            self.current = next(p for p in self.processors if p.group == 0 and mask >> p.number & 1)

    # --- CPUID
    def cpuid(self, leaf, sub):
        p, amd = self.current, self.vendor == b"AuthenticAMD"
        logical = min(255, 1 << (self.core_bits + self.smt_bits))
        if leaf == 0:
            b, d, c = struct.unpack("<3I", self.vendor)
            return 0x10 if amd else 0x16, b, c, d
        if leaf == 1:
            return (0xA20F10 if amd else 0xB0671, (p.apic & 0xFF) << 24 | logical << 16 | 8 << 8, 0x7FFAFBBF,
                    0x178BFBFF | self.hyper_threading << 28 if self.hyper_threading else 0x078BFBFF)
        if leaf == 2 and not amd:
            return 0x00FEFF01, 0xF0, 0, 0
        if leaf == 4 and not amd:
            caches = [(1, 1, 48, 12, 64), (2, 1, 32, 8, 64), (3, 2, 2048, 16, 2048), (3, 3, 36864, 12, 49152)]
            if sub >= len(caches):
                return 0, 0, 0, 0
            kind, level, _, ways, sets = caches[sub]
            return (self.leaf4_cores - 1 << 26 | (logical - 1 if level == 3 else 1) << 14 | level << 5 | kind,
                    ways - 1 << 22 | 63, sets - 1, 0)
        if leaf == 0x80000000:
            return 0x80000021 if amd else 0x80000008, 0, 0, 0
        if 0x80000002 <= leaf <= 0x80000004:
            text = self.name.encode()[:47].ljust(48, b"\0")
            a, b, c, d = struct.unpack_from("<4I", text, 16 * (leaf - 0x80000002))
            return a, b, c, d
        if leaf == 0x80000005 and amd:
            return 0xFF40FF40, 0xFF40FF40, 32 << 24 | 8 << 16 | 1 << 8 | 64, 32 << 24 | 8 << 16 | 1 << 8 | 64
        if leaf == 0x80000006:
            return (0, 0, 512 << 16 | 6 << 12 | 1 << 8 | 64, 64 << 18 | 9 << 12 | 1 << 8 | 64) if amd else \
                (0, 0, 2048 << 16 | 7 << 12 | 64, 0)
        if leaf == 0x80000008:
            return 0x3030, 0, (self.core_bits + self.smt_bits << 12 | self.count_in_package() - 1) if amd else 0, 0
        return 0, 0, 0, 0

    def count_in_package(self):
        return len(self.processors) // self.packages

    # --- Windows
    def models(self, log=None):
        mask64 = 0xFFFFFFFFFFFFFFFF

        def seen(r, *what):
            if log is not None:
                r.m.calls.append(what)

        def get_process_mask(r):
            r.write(r.arg(1), struct.pack("<Q", self.process_now))
            r.write(r.arg(2), struct.pack("<Q", self.system))
            return 1

        def set_process_mask(r):
            mask = r.arg(1) & mask64
            seen(r, "SetProcessAffinityMask", mask)
            if not mask or mask & ~self.system:
                return 0
            self.process_now = self.thread = mask
            self.place(mask)
            return 1

        def set_thread_mask(r):
            mask, old = r.arg(1) & mask64, self.thread
            seen(r, "SetThreadAffinityMask", mask)
            if not mask & self.process_now:
                return 0
            self.thread = mask & self.process_now
            self.place(self.thread)
            return old

        def system_info(r):
            count = bin(self.system).count("1")
            r.write(r.arg(0), struct.pack("<IIQQQIIIHH", 9, 0x1000, 0x10000, 0x7FFFFFFEFFFF, self.system, count, 8664,
                                          0x10000, 6, 0x9E0D))
            return 0

        def logical_information(r):
            data = self.information()
            length = struct.unpack("<I", r.read(r.arg(2), 4))[0]
            r.write(r.arg(2), struct.pack("<I", len(data)))
            assert r.arg(0) & 0xFFFFFFFF == 0xFFFF, "RelationAll"
            if length < len(data) or not r.arg(1):
                return 0
            r.write(r.arg(1), data)
            return 1

        def thread_group(r):
            r.write(r.arg(1), struct.pack("<QHHHH", self.thread, 0, 0, 0, 0))
            return 1

        return {"GetProcessAffinityMask": get_process_mask, "SetProcessAffinityMask": set_process_mask,
                "SetThreadAffinityMask": set_thread_mask, "GetSystemInfo": system_info, "Sleep": lambda r: 0,
                "GetCurrentProcess": lambda r: mask64, "GetCurrentThread": lambda r: mask64 - 1,
                "GetLogicalProcessorInformationEx": logical_information, "GetThreadGroupAffinity": thread_group}

    def masks(self, chosen):
        """GROUP_AFFINITY for each group that has one of the processors `chosen`."""
        out = {}
        for p in chosen:
            out[p.group] = out.get(p.group, 0) | 1 << p.number
        return [struct.pack("<QHHHH", mask, group, 0, 0, 0) for group, mask in sorted(out.items())]

    def information(self):
        """GetLogicalProcessorInformationEx(RelationAll): cores, caches, packages, groups."""
        out = b""

        def add(relation, body):
            nonlocal out
            out += struct.pack("<II", relation, 8 + len(body)) + body

        def by(key):
            found = {}
            for p in self.processors:
                found.setdefault(key(p), []).append(p)
            return found.values()

        for members in by(lambda p: p.core):
            masks = self.masks(members)
            add(0, struct.pack("<BB20xH", len(members) > 1, members[0].kind, len(masks)) + b"".join(masks))
            for level, size in ((1, 48 << 10), (2, 2 << 20)):
                add(2, struct.pack("<BBHII18xH", level, 8, 64, size, 0, 1) + self.masks(members)[0])
        for members in by(lambda p: p.l3):
            for mask in self.masks(members):  # one record for each group in it, as older versions give them
                add(2, struct.pack("<BBHII18xH", 3, 16, 64, 32 << 20, 0, 1) + mask)
        for members in by(lambda p: p.package):
            masks = self.masks(members)
            add(3, struct.pack("<BB20xH", 0, 0, len(masks)) + b"".join(masks))
        sizes = [sum(p.group == g for p in self.processors) for g in range(self.groups)]
        add(4, struct.pack("<HH20x", self.groups, self.groups) + b"".join(
            struct.pack("<BB38xQ", 64, n, (1 << n) - 1) for n in sizes))
        return out


_hooked = {}


def install(m, computer):
    """CPUID in the machine `m` answers as `computer` from now on."""
    if m not in _hooked:
        def hook(uc, _):
            answer = _hooked[m].cpuid(uc.reg_read(X.UC_X86_REG_EAX), uc.reg_read(X.UC_X86_REG_ECX))
            for reg, v in zip((X.UC_X86_REG_RAX, X.UC_X86_REG_RBX, X.UC_X86_REG_RCX, X.UC_X86_REG_RDX), answer):
                uc.reg_write(reg, v & 0xFFFFFFFF)
            return 1
        m.mu.hook_add(UC_HOOK_INSN, hook, None, 1, 0, X.UC_X86_INS_CPUID)
    _hooked[m] = computer
    computer.start()


INTEL, AMD = b"GenuineIntel", b"AuthenticAMD"
COMPUTERS = {c.name: c for c in (
    Computer("Intel, 1 core", INTEL, [[(1, 1, 0)]], smt_bits=0, core_bits=0, hyper_threading=0),
    Computer("Intel, 2 cores with SMT", INTEL, [[(2, 2, 0)]]),
    Computer("Intel, 4 cores", INTEL, [[(4, 1, 0)]], leaf4_cores=8, core_bits=3),
    Computer("Intel, 8 cores with SMT", INTEL, [[(8, 2, 0)]]),
    Computer("Intel, 16 cores with SMT", INTEL, [[(16, 2, 0)]]),
    Computer("Intel, 8P and 16E", INTEL, [[(8, 2, 1), (16, 1, 0)]], leaf4_cores=64, core_bits=6),
    Computer("Intel, 2P and 8E", INTEL, [[(2, 2, 1), (8, 1, 0)]], leaf4_cores=16, core_bits=5),
    Computer("Intel, 64 cores with SMT", INTEL, [[(64, 2, 0)]], leaf4_cores=64),
    Computer("Intel, 8 cores with SMT, held to 4", INTEL, [[(8, 2, 0)]], affinity=0xFF00),
    Computer("Intel, 2 packages of 4 cores", INTEL, [[(4, 1, 0)]], leaf4_cores=4, core_bits=2, packages=2),
    Computer("AMD, 4 cores", AMD, [[(4, 1, 0)]], smt_bits=0, core_bits=2),
    Computer("AMD, 8 cores with SMT", AMD, [[(8, 2, 0)]]),
    Computer("AMD, 2 x 6 cores with SMT", AMD, [[(6, 2, 0)], [(6, 2, 0)]], core_bits=4),
    Computer("AMD, 2 x 8 cores with SMT", AMD, [[(8, 2, 0)], [(8, 2, 0)]]),
    Computer("AMD, 8 x 8 cores with SMT", AMD, [[(8, 2, 0)]] * 8, core_bits=6),
    Computer("AMD, 2 packages of 64 cores with SMT", AMD, [[(8, 2, 0)]] * 8, core_bits=6, packages=2),
)}
