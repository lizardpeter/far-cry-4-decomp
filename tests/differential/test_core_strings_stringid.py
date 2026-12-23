"""code/core/strings/stringid.cpp"""
import random
import struct

rng = random.Random(7)
STRINGS = [None, b"", b"a", b"A", b"CPhysicalFile", b"cphysicalfile", b"\xc9t\xe9 Z[z{@`"]
STRINGS += [bytes(rng.choice(b"abzABZ019_./\\ \xe0\xc0") for _ in range(rng.randrange(1, 70))) for _ in range(80)]


def make(s, *rest):
    return lambda w: [w.alloc(b"\xCD" * 4), 0 if s is None else w.alloc(s + b"\0"), *rest]


CASES = [
    {"name": "?SetContent@CStringID@@AEAAXPEBD_N1@Z", "ret": "void", "inputs": [
        make(s, case, resolve) for s in STRINGS for case in (0, 1) for resolve in (0, 1)]},
    {"name": "?SetContent@CStringID@@AEAAXPEBD_N1K@Z", "ret": "void", "inputs": [
        make(s, case, resolve, n) for s in STRINGS for case in (0, 1) for resolve in (0, 1)
        for n in {0, len(s or b"") // 2, len(s or b"xx")}]},
    {"name": "?LogStr@CStringID@@QEBA?AV?$ndFixedString@$0BPP@@@XZ", "ret": "ptr", "inputs": [
        (lambda w, v=v: [w.alloc(struct.pack("<I", v)), w.alloc(b"\xCD" * 0x208)])
        for v in [0, 1, 0xFFFFFFFF, 0x80000000, 0x1234ABCD] + [rng.getrandbits(32) for _ in range(40)]]},
]
