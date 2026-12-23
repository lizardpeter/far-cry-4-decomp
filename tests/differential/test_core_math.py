"""code/core/math/math.cpp. Floats compare bit for bit. No NaN goes in and no input makes one: the original is compiled
with fast floating point, so its NaN behaviour is not the source's (src/code/core/math/math.cpp). The headers' inline
functions are emitted by src/code/core/math/inlines.cpp."""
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


# --- the headers
def single(fn):
    """A model of a C runtime function of floats: the host's, rounded. Both sides call the same one."""
    return lambda r: ("f", f32(fn(*(r.f32(i) for i in range(fn.__code__.co_argcount)))))


# those the harness has no model for
CRT = {
    "fmodf": single(lambda x, y: math.fmod(x, y)),
    "asinf": single(lambda x: math.asin(x)),
    "acosf": single(lambda x: math.acos(x)),
}
PI = f32(math.pi)
TWO_PI = f32(2 * math.pi)
HALF_PI = f32(math.pi / 2)
OUT = bytes(64)  # where a returned object goes


def angle():
    kind = rng.randrange(6)
    if kind < 2:
        return f32(rng.uniform(-math.pi, math.pi))
    if kind == 2:
        return f32(rng.uniform(-50, 50))
    if kind == 3:
        return f32(rng.uniform(-1e-6, 1e-6))
    return rng.choice((0.0, -0.0, PI, -PI, TWO_PI, -TWO_PI, HALF_PI, -HALF_PI, f32(3 * math.pi / 2)))


def angles():
    return vec(angle(), angle(), angle())


def small():
    return f32(rng.uniform(-3, 3)) if rng.randrange(4) else rng.choice((0.0, -0.0, 1.0, -1.0, 0.5))


def unit(n):
    while True:
        v = [rng.uniform(-1, 1) for _ in range(n)]
        length = math.sqrt(sum(x * x for x in v))
        if length > 0.1:
            return [x / length for x in v]


def rows(q, t=(0.0, 0.0, 0.0), w=(0.0, 0.0, 0.0, 1.0)):
    """The rotation of a unit quaternion as Matrix44_tpl's 16 floats."""
    x, y, z, s = q
    r = [1 - 2 * (y * y + z * z), 2 * (x * y + s * z), 2 * (x * z - s * y), w[0],
         2 * (x * y - s * z), 1 - 2 * (x * x + z * z), 2 * (y * z + s * x), w[1],
         2 * (x * z + s * y), 2 * (y * z - s * x), 1 - 2 * (x * x + y * y), w[2], *t, w[3]]
    return vec(*r)


def rotation():
    return rows(unit(4), [number() for _ in range(3)])


def matrix():
    return vec(*(small() for _ in range(16)))


def regular():
    """A matrix whose inverse is of ordinary size."""
    while True:
        m = [small() for _ in range(16)]
        a = [m[i:i + 4] for i in range(0, 16, 4)]
        det = 1.0
        for i in range(4):
            p = max(range(i, 4), key=lambda r: abs(a[r][i]))
            a[i], a[p] = a[p], a[i]
            det *= a[i][i]
            if abs(det) < 1e-3:
                break
            for r in range(i + 1, 4):
                k = a[r][i] / a[i][i]
                a[r] = [x - k * y for x, y in zip(a[r], a[i])]
        else:
            return vec(*m)


EDGES = (0.0, -0.0, PI, -PI, TWO_PI, -TWO_PI, f32(3.1415925), f32(-3.1415925), f32(6.283185), 1.0, -1.0, 7.0, -7.0,
         20.0, -20.0, 1e-7, -1e-7)
PAIRS = [(a, b) for a in EDGES for b in EDGES] + [(angle(), angle()) for _ in range(500)]
TRIPLES = [vec(a, b, c) for a in (0.0, HALF_PI, -1.0) for b in (0.0, HALF_PI, 2.0) for c in (0.0, PI, -3.0)] + \
          [angles() for _ in range(300)]
TOWARDS = [(a, b, s) for a, b in PAIRS[::3] for s in (0.0, f32(0.01), 1.0, 4.0, -1.0)]
AXES = [vec(*v) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1), (0, 0, -1), (0, 0, 0), (0, -2, 0), (0, 2, 5), (-1, 0, 0),
                          (-1, -1, -1), (3, 0, 4))]
DIRECTIONS = AXES + [vec(*vector(3)) for _ in range(300)]
# roll at and around a right angle, where SetFromMatrix changes method (0.01 from it) and clamps
GIMBAL = [rows((0, math.sin(h / 2), 0, math.cos(h / 2))) for s in (1, -1) for d in (0, 1e-3, 0.0099, 0.0101, 0.05)
          for h in (s * (math.pi / 2 - d),)] + [vec(0, 0, z, 0, 1, 2, 3, 0, 4, 5, 6, 0, 0, 0, 0, 1) for z in (1.5, -1.5, 1, -1)]
MATRICES = [rotation() for _ in range(200)] + [matrix() for _ in range(100)]
# half turns and near ones take each branch of the conversions to quaternions
TURNS = [rows(q) for q in ((0, 0, 0, 1), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0.6, 0.8, 0, 0), (0, 0.6, 0.8, 0),
                           (0.6, 0, 0.8, 0), (0.5, 0.5, 0.5, 0.5), (0.9, 0.3, 0.1, 0.05), (0.1, 0.9, 0.3, 0.05),
                           (0.1, 0.3, 0.9, 0.05))] + MATRICES
# one where the root in ToQuaternion is of zero: diagonals whose largest is the first, second, third
TURNS += [vec(*(d[i // 5] if i % 5 == 0 else 0.5 for i in range(16))) for d in
          ((-0.25, -0.25, 0.5, 1), (0, 0.5, -0.5, 1), (-1, -1, -1, 1), (0, 0, 0, 1), (-0.5, 0, 0.5, 1))]
# two diagonals tie for the largest, and the rest isn't symmetric
TURNS += [vec(*(d[i // 5] if i % 5 == 0 else f32(0.1 * i) for i in range(16))) for d in
          ((-0.25, -0.25, -0.5, 1), (-0.5, -0.25, -0.25, 1), (-0.25, -0.5, -0.25, 1), (-1, -1, -1, 1))]
QUATERNIONS = [vec(*q) for q in ((0, 0, 0, 1), (1, 0, 0, 0), (0, 2, 0, 0), (0, 0, 0, 0))] + \
              [vec(*unit(4)) for _ in range(150)] + [vec(*(small() for _ in range(4))) for _ in range(50)]
TRANSFORMS = [vec(*(unit(4) if k % 3 else [small() for _ in range(3)] + [2.0]),
                  *((number(), number(), number()) if k % 4 else (0.0, -0.0, 0.0)), 0.0) for k in range(200)]
TRANSFORMS += [vec(*unit(4), *v, 0.0) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]


def pick(xs):
    return rng.choice(xs)


def points(count=300):
    return [vec(number(), number(), number()) for _ in range(count)]


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "note": NOTE, "imports": CRT})


V3, A3, M4, Q4 = "V?$ndVec_tpl@M$02@@", "V?$ndAngle3@M@@", "U?$Matrix44_tpl@M@@", "V?$Quaternion4@M@Gear@@"
WITH_POINT = [[pick(MATRICES), OUT, p] for p in points()]
AT_UP = [[matrix(), vec(*vector(3)), vec(*vector(3))] for _ in range(300)]

case("??0?$ndAngle@M@@QEAA@AEBV0@@Z", "ptr", [[OUT, vec(a)] for a in EDGES])
case("?Snap@?$ndAngle@M@@QEAAXXZ", "void", [[vec(a)] for a, _ in PAIRS])
case("?SnapPI@?$ndAngle@M@@QEAAXXZ", "void", [[vec(a)] for a, _ in PAIRS])
case("?GetShortestDif@?$ndAngle@M@@SA?AV1@AEBV1@0@Z", "ptr", [[OUT, vec(a), vec(b)] for a, b in PAIRS])
case("?RotateTowards@?$ndAngle@M@@SA?AV1@AEBV1@0M@Z", "ptr", [[OUT, vec(a), vec(b), ("f", s)] for a, b, s in TOWARDS])
case("?IsZero@?$ndAngle3@M@@QEBA_NXZ", "bool",
     [[vec(*(v if i == k else 0.0 for i in range(3)))] for k in range(3)
      for v in (0.0, -0.0, f32(1e-6), f32(-1e-6), f32(1.1e-6), f32(-1.1e-6), 1.0)] + [[t] for t in TRIPLES])
case("?SetFromDir@?$ndAngle3@M@@QEAAXAEBV?$ndVec_tpl@M$02@@@Z", "void", [[OUT, d] for d in DIRECTIONS])
case(f"?SetFromMatrix@?$ndAngle3@M@@QEAAXAEB{M4}@Z", "void",
     [[OUT, m] for m in TURNS + GIMBAL])
case("?ToDir@?$ndAngle3@M@@QEBA?AV?$ndVec_tpl@M$02@@XZ", "ptr", [[t, OUT] for t in TRIPLES])
case("?ToQuaternion@?$ndAngle3@M@@QEBA?AV?$Quaternion4@M@Gear@@XZ", "ptr", [[t, OUT] for t in TRIPLES])
case("?RotateVector@?$ndAngle3@M@@QEBA?AV?$ndVec_tpl@M$02@@AEBV2@@Z", "ptr", [[t, OUT, p] for t, p in zip(TRIPLES, points(400))])
case("?RotateTowards@?$ndAngle3@M@@SA?AV1@AEBV1@0M@Z", "ptr",
     [[OUT, angles(), angles(), ("f", s)] for s in (0.0, f32(0.1), 1.0, 2.0, 4.0) for _ in range(80)])
case("?Lerp@?$ndAngle3@M@@SA?AV1@MAEBV1@0@Z", "ptr",
     [[OUT, ("f", l), angles(), angles()] for l in (0.0, 1.0, f32(0.3)) for _ in range(150)])
case("?Clamp@?$ndAngle3@M@@SA?AV1@V1@00@Z", "ptr", [[OUT, angles(), angles(), angles()] for _ in range(500)])
case("??$IsEquivalent@M@@YA_NAEBV?$ndAngle3@M@@0@Z", "bool",
     [[vec(0, 0, 0), vec(*(f32(d) if i == k else 0.0 for i in range(3)))] for k in range(3)
      for d in (0.0, 9e-7, -9e-7, 1.1e-6, -1.1e-6)] + [[vec(1, 2, 3), vec(f32(1.0000004), f32(2.0000005), 3)],
                                                       [vec(1, 2, 3), vec(f32(1.0000004), 2, f32(3.0000008))]] +
     [[angles(), angles()] for _ in range(100)])
case(f"?SetRotationXYZ44@?$Matrix44_tpl@M@@QEAAXAEB{A3}AEB{V3}@Z", "void", [[OUT, t, p] for t, p in zip(TRIPLES, points(400))])
case(f"?SetRotationZYX44@?$Matrix44_tpl@M@@QEAAXAEB{A3}AEB{V3}@Z", "void", [[OUT, t, p] for t, p in zip(TRIPLES, points(400))])
case(f"?SetToAlignAtUseUp@?$Matrix44_tpl@M@@QEAAXAEB{V3}0@Z", "void", AT_UP)
case(f"?SetToAlignUpUseAt@?$Matrix44_tpl@M@@QEAAXAEB{V3}0@Z", "void", AT_UP)
case(f"?SetToAlignUpUseLeft@?$Matrix44_tpl@M@@QEAAXAEB{V3}0@Z", "void", AT_UP)
case("?NoScale@?$Matrix44_tpl@M@@QEAAXXZ", "void", [[regular()] for _ in range(200)] + [[rotation()] for _ in range(50)])
case("?Invert44@?$Matrix44_tpl@M@@QEAAXXZ", "void", [[regular()] for _ in range(400)] + [[rotation()] for _ in range(50)])
case("?SetOrthogonalInverse@?$Matrix44_tpl@M@@QEAAXXZ", "void", [[m] for m in MATRICES])
case(f"?TransformPointHomogenous4@?$Matrix44_tpl@M@@QEBA?AV?$ndVec_tpl@M$03@@AEB{V3}@Z", "ptr", WITH_POINT)
for name in ("TransformVector", "TransformPoint", "InvTransformVector", "InvTransformPoint"):
    case(f"?{name}@?$Matrix44_tpl@M@@QEBA?A{V3}AEBV2@@Z", "ptr", WITH_POINT)
case(f"?TransformPoint@?$Matrix44_tpl@M@@QEBAXAEB{V3}AEAV2@@Z", "void", [[pick(MATRICES), p, OUT] for p in points()])
case(f"?SetFromQuaternion@?$Matrix44_tpl@M@@QEAAXAEB{Q4}AEB{V3}@Z", "void", [[OUT, q, p] for q, p in zip(QUATERNIONS, points())])
case("??X?$Matrix44_tpl@M@@QEAAXAEBU0@@Z", "void", [[pick(MATRICES), pick(MATRICES)] for _ in range(200)])
case("??D?$Matrix44_tpl@M@@QEBA?AU0@AEBU0@@Z", "ptr", [[pick(MATRICES), OUT, pick(MATRICES)] for _ in range(200)])
case(f"??$GetTRSMatrix@M@@YAXAEA{M4}AEB{V3}AEB{A3}1@Z", "void",
     [[OUT, vec(small(), small(), small()), t, p] for t, p in zip(TRIPLES, points(400))])
case(f"??$ToNormalizedQuaternion@M@@YA?A{Q4}AEB{M4}@Z", "ptr", [[OUT, m] for m in TURNS])
case(f"??$ToQuaternion@M@@YA?A{Q4}AEB{M4}@Z", "ptr", [[OUT, m] for m in TURNS])
TWO = [[a, b] for a in AXES[:4] + AXES[-5:] for b in AXES[:4] + AXES[-5:]] + \
      [[vec(*vector(3)), vec(*vector(3))] for _ in range(300)] + \
      [[vec(x, y, z), vec(f32(k * x), f32(k * y), f32(k * z))] for x, y, z in (unit(3) for _ in range(40)) for k in (1, -1, 3)]
case(f"?QuatFromVectors@@YA?A{Q4}AEB{V3}0@Z", "ptr", [[OUT, *t] for t in TWO])
case(f"?CalcAngleBetween@@YAMAEB{V3}0@Z", "float",
     TWO + [[vec(f32(0.05), 0, 0), vec(f32(s * 0.15), f32(0.05), 0)] for s in (1, -1, 2)] + [[AXES[4], AXES[0]]])
case(f"?GetRotated@@YA?A{V3}AEBV1@0M@Z", "ptr",
     [[OUT, p, vec(*unit(3)), ("f", angle())] for p in points()])
case(f"?GetPlane@@YA?AUPlane@@AEB{V3}00@Z", "ptr",
     [[OUT, *(vec(small(), small(), small()) for _ in range(3))] for _ in range(300)])
case("??$NormalizeAnyWithEpsilon@M$02@@YAXAEAV?$ndVec_tpl@M$02@@M@Z", "void",
     [[vec(3, 0, 4), ("f", e)] for e in (0.0, 4.0, 5.0, 6.0)] + [[vec(*vector(3)), ("f", f32(1e-6))] for _ in range(200)] +
     [[vec(0, 0, 0), ("f", 0.0)]])
case("??8?$ndVec_tpl@M$02@@QEBA_NAEBV0@@Z", "bool",
     [[vec(1, 2, 0), vec(*v)] for v in ((1, 2, 0), (1, 2, -0.0), (2, 2, 0), (1, 1, 0), (1, 2, 1))])
case("?NomadSafeAcosf@@YAMM@Z", "float", [f(x) for x in (0.0, 1.0, -1.0, 1.5, -1.5, f32(0.3), f32(-0.3))])
case("?Roundf@@YAMMM@Z", "float",
     [f(x, b) for x in (0.0, -0.0, 0.5, -0.5, 2.4, 2.5, -2.4, -2.5, 1e6) for b in (1.0, 0.5, 10.0, f32(0.1))] +
     [f(f32(rng.uniform(-100, 100)), f32(rng.uniform(0.01, 10))) for _ in range(300)])
case("?ndFrac@@YAMM@Z", "float",
     [f(x) for x in (0.0, -0.0, 1.0, -1.0, 1.25, -1.25, 0.5, -0.5, 2147483648.0, -2147483648.0, 1e10, -1e10, 8388607.5,
                     -8388607.5)] + [f(number()) for _ in range(300)])
case("?NormalCurveInterpol@@YAMM@Z", "float", [f(f32(i / 50)) for i in range(-60, 61)])
case("??DndRigidTransform@@QEBA?AV0@AEBV0@@Z", "ptr", [[pick(TRANSFORMS), OUT, pick(TRANSFORMS)] for _ in range(200)])
case("?SetInverse@ndRigidTransform@@QEAAAEBV1@XZ", "ptr", [[t] for t in TRANSFORMS])
