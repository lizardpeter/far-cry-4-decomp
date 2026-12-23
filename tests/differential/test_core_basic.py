"""code/core/basic: crc.cpp and random.cpp."""
import random
import struct

rng = random.Random(4)

TEXTS = [b"", b"a", b"A", b"123456789", b"Hello, World", b"HELLO, WORLD", b"graphics\\characters\\ajay.xbg",
         bytes(range(1, 256)), b"\xc0\xdf\xe0\xff@[`{", b"x" * 1000] + \
        [bytes(rng.randrange(1, 256) for _ in range(rng.randrange(1, 80))) for _ in range(150)]
BLOCKS = TEXTS + [b"\0", b"\0" * 64, bytes(range(256))] + \
         [bytes(rng.randrange(256) for _ in range(rng.randrange(1, 80))) for _ in range(150)]
STRINGS = [[t + b"\0"] for t in TEXTS] + [[b"stop\0here\0"]]
SIZED = [[b + b"#", len(b)] for b in BLOCKS] + \
        [[b"some data", n] for n in (0, 1, 8, 0x80000000, 0xFFFFFFFF)]  # a length is a signed count
CHAIN32 = [[rng.choice((0, 0xFFFFFFFF, rng.getrandbits(32))), b + b"#", len(b)] for b in BLOCKS]
CHAIN64 = [[rng.choice((0, (1 << 64) - 1, rng.getrandbits(64))), b + b"#", len(b)] for b in BLOCKS]

SEEDS = [0, 1, 2, 0x7FFF, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF] + \
        [rng.getrandbits(32) for _ in range(300)]
STATE = {"globalRandom": 4}
STATES = [[{"globalRandom": struct.pack("<I", s)}] for s in SEEDS]

DATA = [{"name": "CRCtable32", "size": 1024}, {"name": "CRCtable64", "size": 2048, "va": 0x1825B1600}]
CASES = [
    {"name": "?AppendToCRC@@YAKKPEBDK@Z", "ret": "u32", "inputs": CHAIN32},
    {"name": "?CreateCRC@@YAKPEBD@Z", "ret": "u32", "inputs": STRINGS},
    {"name": "?CreateCRC@@YAKPEBDK@Z", "ret": "u32", "inputs": SIZED},
    {"name": "?CreateCRCNoCase@@YAKPEBDK@Z", "ret": "u32", "inputs": SIZED},
    {"name": "?CreateCRCNoCase@@YAKPEBD@Z", "ret": "u32", "inputs": STRINGS},
    {"name": "?AppendToCRC64@@YA_K_KPEBDK@Z", "ret": "u64", "inputs": CHAIN64},
    {"name": "?CreateCRC64@@YA_KPEBD@Z", "ret": "u64", "inputs": STRINGS},
    {"name": "?CreateCRC64@@YA_KPEBDK@Z", "ret": "u64", "inputs": SIZED},
    {"name": "?CreateCRC64NoCase@@YA_KPEBD@Z", "ret": "u64", "inputs": STRINGS},
    {"name": "?ndRandSeed@@YAXK@Z", "ret": "void", "globals": STATE, "inputs": [[s] for s in SEEDS]},
    {"name": "?ndRandGetSeed@@YAKXZ", "ret": "u32", "globals": STATE, "inputs": STATES},
    {"name": "?ndRandUInt@@YAKXZ", "ret": "u32", "globals": STATE, "inputs": STATES},
    {"name": "?ndRandU32@@YAKXZ", "ret": "u32", "globals": STATE, "inputs": STATES},
    {"name": "?ndRandFloat@@YAMXZ", "ret": "float", "globals": STATE, "inputs": STATES},
]
