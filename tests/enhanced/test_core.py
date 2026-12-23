"""P0001, P0002"""
import math
import random

rng = random.Random(8)
F = lambda *x: [("f", v) for v in x]  # noqa: E731


def smoothing(call):
    def after(seconds, fps, speed=5.0, original=False):
        v = 0.0
        for _ in range(round(seconds * fps)):
            v = call(F(v, 1.0, 1 / fps, speed), original)
        return v
    exact = 1 - math.exp(-5 * 0.25)
    for fps in (20, 60, 144, 480, 1000):
        assert abs(after(0.25, fps) - exact) < 1e-3, f"{fps} fps ends at {after(0.25, fps)}, not {exact}"
    assert after(0.25, 20, original=True) - after(0.25, 144, original=True) > 0.02, "the original should depend on it"
    assert call(F(0.9, 1.0, 0.001, 5.0), True) == 1.0 and call(F(0.9, 1.0, 0.001, 5.0)) < 0.91, "the early jump"


def long_length(empty):
    def check(call):
        size = 0x80000010
        # the original returns the checksum of nothing; ours reads on, here into unmapped memory
        assert call([b"abc", size], True) == empty
        try:
            call([b"abc", size])
        except Exception:
            return
        assert False, "the long length was skipped"
    return check


BLOCKS = [[rng.randbytes(n + 1), n] for n in (0, 1, 3, 64, 1000)]
CASES = [
    {"name": "?DeltaInterpolateTo@@YAMMMMM@Z", "ret": "float", "check": smoothing,
     "same": [F(2.0, 3.0, 0.0, 5.0), F(1.0, 1.0, 0.1, 5.0), F(1.0, 1.0005, 0.1, 5.0), F(4.0, 9.0, 10.0, 60.0)]},
    {"name": "?CreateCRC@@YAKPEBDK@Z", "ret": "u32", "same": BLOCKS, "check": long_length(0)},
    {"name": "?CreateCRCNoCase@@YAKPEBDK@Z", "ret": "u32", "same": BLOCKS, "check": long_length(0)},
    {"name": "?CreateCRC64@@YA_KPEBDK@Z", "ret": "u64", "same": BLOCKS, "check": long_length(0)},
]
