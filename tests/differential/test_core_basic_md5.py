"""code/core/basic: md5.cpp, decompress.cpp"""
import random
import struct

START = struct.pack("<6I", 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0, 0)


def hashing(length, bits=0, high=0):
    """A CMD5Hash in the middle of a message, and the rest of it."""
    def setup(w):
        rng = random.Random(length * 1000 + bits)
        state = rng.randbytes(64) + rng.randbytes(16) + struct.pack("<II", bits & 0xFFFFFFFF, high)
        return [w.alloc(state), w.alloc(rng.randbytes(length) or b"x"), length]
    return setup


def finishing(length):
    return lambda w: [w.alloc(random.Random(length).randbytes(64) + START[:16] + struct.pack("<II", length * 8 & 0xFFFFFFFF, 0)),
                      w.alloc(b"\xCC" * 16)]


def margin(n):
    out = []
    while n >= 0x80 and len(out) < 3:
        out.append(n & 0x7F | 0x80)
        n >>= 7
    return bytes(out + [n])


def decode(r):
    dest_len = r.m.u64(r.arg(1))
    r.m.calls.append(("decode", r.arg(0), dest_len, r.arg(2), r.arg(3), r.arg(4), *(r.arg(i) & 0xFFFFFFFF for i in (5, 6)),
                      r.arg(7), r.arg(8) & 0xFFFFFFFF))
    return r.arg(0) & 1


def packed(n, size, result=0):
    return lambda w: [0x5000 + result, 0x12345, w.alloc(margin(n) + bytes(64)), size, 0x7000, 0x4000]


CASES = [
    {"name": "?Start@CMD5Hash@@QEAAXXZ", "ret": "void", "inputs": [lambda w: [w.alloc(b"\xCC" * 0x58)]]},
    {"name": "?Append@CMD5Hash@@QEAAXPEBEK@Z", "ret": "void",
     "inputs": [hashing(n, 8 * u) for n in (0, 1, 7, 55, 63, 64, 65, 127, 128, 200) for u in (0, 1, 8, 63, 64, 100)]
     + [hashing(n, 0xFFFFFFC0, 2) for n in (7, 8, 9, 100)]},
    {"name": "?Finish@CMD5Hash@@QEAAXAEAUSMD5Digest@@@Z", "ret": "void",
     "inputs": [finishing(n) for n in (0, 1, 55, 56, 57, 63, 64, 119, 120, 0x1FFFFFFF)]},
    {"name": "?LZMA_DecompressInPlace@@YA_NPEAXK0K0K@Z", "ret": "bool",
     "inputs": [packed(n, s, r) for n in (0, 1, 0x7F, 0x80, 0x3FFF, 0x4000, 0x1FFFFF, 0x200000, 0x5FFFFFF)
                for s, r in ((n + 5, 0), (n + 30, 0), (n + 30, 1), (0x7000000, 0), (5, 0), (6, 0))]
     + [packed(n, n + k) for n in (0, 0x90, 0x5000) for k in range(4)],
     "fakes": {"?LzmaDecodeInPlace@@YAHPEAEPEA_KPEBE_K2II0I@Z": decode}},
]
