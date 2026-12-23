"""code/core/math/math.cpp. Floats compare bit for bit. No NaN goes in and no input makes one: the original is compiled
with fast floating point, so its NaN behaviour is not the source's (src/code/core/math/math.cpp)."""
import math
import random
import struct

rng = random.Random(44)


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def number():
    kind = rng.randrange(5)
    if kind == 0:
        return f32(rng.uniform(-1, 1))
    if kind == 1:
        return f32(rng.uniform(-5000, 5000))
    if kind == 2:
        return f32(math.copysign(10.0 ** rng.uniform(-6, 9), rng.choice((-1, 1))))
    return rng.choice((0.0, -0.0, 1.0, -1.0, 0.5, 100.0, f32(0.001), f32(-0.001), f32(1e-5)))


def f(*xs):
    return [("f", x) for x in xs]


def vec(*xs):
    return struct.pack(f"<{len(xs)}f", *xs)


def vector(n):
    while True:
        v = [number() for _ in range(n)]
        if f32(sum(f32(x * x) for x in v)) > 1e-30:
            return v


INTERPOLATE = [f(a, b, t, s) for a, b in ((0.0, 0.0), (1.0, 2.0), (2.0, 1.0), (5.0, f32(5.0009)), (5.0, f32(5.0011)))
               for t in (0.0, -0.0, f32(1 / 60), 1.0) for s in (0.0, 1.0, 5.0, 1000.0, -3.0)] + \
              [f(number(), number(), number(), number()) for _ in range(3000)]
RANGES = [f(v, 0.0, 10.0, -1.0, 1.0) for v in (-5.0, 0.0, 2.5, 10.0, 20.0)] + \
         [f(3.0, 2.0, 2.0, 7.0, 9.0), f(3.0, 0.0, -0.0, 7.0, 9.0)] + \
         [f(*(number() for _ in range(5))) for _ in range(3000)]
STEPS = [[vec(*c), vec(*d), *f(t, s)] for c in ((0.0, 0.0), (1.0, -1.0), (5.0, 3.0)) for d in ((0.0, 0.0), (2.0, -2.0))
         for t in (0.0, f32(1 / 60), 1.0) for s in (0.0, 1.0, 60.0)] + \
        [[vec(number(), number()), vec(number(), number()), *f(number(), number())] for _ in range(3000)]
LINES = [[vec(0, 0, 5), vec(0, 0, -1), vec(0, 0, 0), vec(0, 0, 2), vec(9, 9, 9)],   # straight down onto the ground
         [vec(0, 0, 5), vec(1, 0, 0), vec(0, 0, 0), vec(0, 0, 1), vec(9, 9, 9)],    # parallel: no point
         [vec(0, 0, 5), vec(1, 0, f32(1e-5)), vec(0, 0, 0), vec(0, 0, 1), vec(9, 9, 9)],
         [vec(0, 0, 5), vec(1, 0, f32(1.1e-5)), vec(0, 0, 0), vec(0, 0, 1), vec(9, 9, 9)]] + \
        [[vec(*vector(3)), vec(*vector(3)), vec(*vector(3)), vec(*vector(3)), vec(9, 9, 9)] for _ in range(3000)]

NOTE = "finite inputs; NaN behaviour is fast-math dependent"
CASES = [
    {"name": "?IntersectLineWithPlane@@YA_NAEBV?$ndVec_tpl@M$02@@000AEAV1@@Z", "ret": "bool", "inputs": LINES, "note": NOTE},
    {"name": "?InterpolateVector@@YAXAEAV?$ndVec_tpl@M$01@@AEBV1@MM@Z", "ret": "void", "inputs": STEPS, "note": NOTE},
    {"name": "?DeltaInterpolateTo@@YAMMMMM@Z", "ret": "float", "inputs": INTERPOLATE, "note": NOTE},
    {"name": "?MapValueOntoRange@@YAMMMMMM@Z", "ret": "float", "inputs": RANGES, "note": NOTE},
]
