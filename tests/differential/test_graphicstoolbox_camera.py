"""code/graphicstoolbox: camera.cpp, camera/simplecamera.cpp, controlcamera.cpp, two functions of projectionmatrix.cpp; and
code/graphicsrenderer/helpers/camerahelper.cpp's conversion from the game's camera to the renderer's. Floats compare bit
for bit; no NaN goes in."""
import math
import random
import struct

rng = random.Random(45)


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def vec(*xs):
    return struct.pack(f"<{len(xs)}f", *xs)


def single(fn):
    return lambda r: ("f", f32(fn(*(r.f32(i) for i in range(fn.__code__.co_argcount)))))


CRT = {"tanf": single(lambda x: math.tan(x)), "atanf": single(lambda x: math.atan(x)),
       "sinf": single(lambda x: math.sin(x)), "cosf": single(lambda x: math.cos(x))}
CASES = []


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": CRT, "note": "finite inputs"})


def number(size=1000.0):
    return f32(rng.uniform(-size, size))


def unit(n=3):
    while True:
        v = [rng.uniform(-1, 1) for _ in range(n)]
        length = math.sqrt(sum(x * x for x in v))
        if length > 0.1:
            return [x / length for x in v]


def axes():
    """Right, forward and up of a random camera."""
    x, y, z, s = unit(4)
    return ([1 - 2 * (y * y + z * z), 2 * (x * y + s * z), 2 * (x * z - s * y)],
            [2 * (x * y - s * z), 1 - 2 * (x * x + z * z), 2 * (y * z + s * x)],
            [2 * (x * z + s * y), 2 * (y * z - s * x), 1 - 2 * (x * x + y * y)])


IDENTITY = vec(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)


def zoom():
    """A part of the screen, as MatrixScreenZoom makes."""
    return vec(rng.uniform(1, 4), 0, 0, 0, 0, rng.uniform(1, 4), 0, 0, 0, 0, 1, 0, rng.uniform(-1, 1), rng.uniform(-1, 1), 0, 1)


def fov():
    return f32(rng.uniform(0.2, 2.6))


def control(w, angles=None, ortho=False, zoomed=None, straight=True):
    """A CControlCamera ready for Update."""
    c = w.alloc(bytes(0x420))
    w.u8(c + 8, angles is not None)
    w.write(c + 0xC, vec(*(angles or (0, 0, 0))))
    w.f32(c + 0x18, f32(rng.choice((16 / 9, 4 / 3, 21 / 9, 0.8))))
    w.u32(c + 0x20, ortho)
    w.write(c + 0x1F0, vec(number(), number(), number()))
    near = f32(rng.choice((0.1, 0.25, 1.0)))
    w.write(c + 0x220, vec(near, f32(rng.uniform(50, 4000)), fov(), fov()))
    w.write(c + 0x3B0, vec(f32(rng.uniform(1, 100)), f32(rng.uniform(1, 100))))
    w.write(c + 0x3C0, IDENTITY if zoomed is None else zoomed)
    _, front, up = axes()
    w.write(c + 0x400, vec(*front, *(up if straight else unit())))
    return c


def updated(seed, **how):
    """A camera with every matrix set, by the original's own Update for both sides."""
    def make(w):
        rng.seed(seed)
        return control(w, **how)
    return make


def update(seed, invert, **how):
    def setup(w):
        rng.seed(seed)
        if how.get("angles"):
            how["angles"] = tuple(number(4) for _ in range(3))
        if how.get("zoomed"):
            how["zoomed"] = zoom()
        return [control(w, **how), int(invert)]
    return setup


UPDATES = [update(100 + i, i & 1, angles=i % 3 == 0, zoomed=i % 4 == 1, ortho=i % 5 == 0, straight=i % 7 != 0)
           for i in range(120)]
case("?Update@CControlCamera@@QEAAX_N@Z", "void", UPDATES)


def randomised(size):
    """Bytes that show what a constructor leaves alone."""
    return bytes((i * 37 + 11) & 0xFF for i in range(size))


case("??0CCamera@@QEAA@XZ", "ptr", [[randomised(0x3B0)]])
case("??0CControlCamera@@QEAA@XZ", "ptr", [[randomised(0x420)]])
case("??0CSimpleCamera@@QEAA@XZ", "ptr", [[randomised(0x98)]])
case("?SetViewportResolution@CControlCamera@@QEAAXMM@Z", "void", [[bytes(0x420), ("f", 3.0), ("f", 5.0)]])
for name in ("SetDirection", "SetUp"):
    case(f"?{name}@CControlCamera@@QEAAXAEBV?$ndVec_tpl@M$02@@@Z", "void",
         [[bytes(0x420), vec(number(), number(), number())] for _ in range(60)])
LENSES = [[bytes(64), *(("f", x) for x in (fov(), fov(), *rng.choice(((f32(0.1), 1000.0), (2000.0, 0.25), (1.0, 2.0)))))]
          for _ in range(100)]
case("?MatrixPerspectiveFovRH@@YA?AU?$Matrix44_tpl@M@@MMMM@Z", "ptr", LENSES)
case("?MatrixInversePerspectiveFovRH@@YA?AU?$Matrix44_tpl@M@@MMMM@Z", "ptr", LENSES)


def camera(w):
    """A CCamera with ordinary view, inverse projection and view projection matrices."""
    c = w.alloc(bytes(0x3B0))
    right, front, up = axes()
    eye = [number(), number(), number()]
    dot = lambda a, b: sum(x * y for x, y in zip(a, b))
    view = [[right[i], up[i], -front[i], 0] for i in range(3)] + [[-dot(right, eye), -dot(up, eye), dot(front, eye), 1]]
    near, far = 0.25, 1000.0
    half = math.tan(fov() / 2)
    a, b, z, t = 1 / half, 16 / 9 / half, far / (near - far), near * far / (near - far)
    proj = [[a, 0, 0, 0], [0, b, 0, 0], [0, 0, z, -1], [0, 0, t, 0]]
    both = [[sum(view[r][k] * proj[k][i] for k in range(4)) for i in range(4)] for r in range(4)]
    w.u32(c + 0x20, rng.randrange(2))
    w.write(c + 0x30, vec(*sum(view, [])))
    w.write(c + 0xB0, vec(*right, 0, *front, 0, *up, 0, *eye, 1))
    w.write(c + 0xF0, vec(*sum(proj, [])))
    w.write(c + 0x130, vec(1 / a, 0, 0, 0, 0, 1 / b, 0, 0, 0, 0, 0, 1 / t, 0, 0, -1, z / t))
    w.write(c + 0x170, vec(*sum(both, [])))
    w.write(c + 0x1F0, vec(*eye))
    return c, eye, front


def project(seed, world, place):
    def setup(w):
        rng.seed(seed)
        c, eye, front = camera(w)
        d = {"before": rng.uniform(1, 500), "behind": rng.uniform(-500, -1), "between": rng.uniform(0.01, 0.2)}.get(place)
        p = [number(), number(), number()] if d is None else [e + f * d for e, f in zip(eye, front)]
        if place == "origin":  # w is exactly 0
            w.write(c + 0x170, vec(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 2, 0))
            p = [3.0, 4.0, 0.0]
        m = 0
        if world:
            x, y, z = axes()
            m = w.alloc(vec(*x, 0, *y, 0, *z, 0, number(5), number(5), number(5), 1))
        return [c, w.alloc(bytes(16)), vec(*p), m]
    return setup


PROJECT = [project(300 + i, i % 2, place) for i in range(40) for place in ("before", "behind", "between", "any")] + \
          [project(1, 0, "origin")]
case("?ProjectWithoutWDivision@CCamera@@QEBA?AV?$ndVec_tpl@M$03@@AEBV?$ndVec_tpl@M$02@@PEBU?$Matrix44_tpl@M@@@Z", "ptr", PROJECT)
case("?Project@CCamera@@QEBA?AV?$ndVec_tpl@M$02@@AEBV2@PEBU?$Matrix44_tpl@M@@@Z", "ptr", PROJECT)


def cache(seed):
    def setup(w):
        rng.seed(seed)
        return [camera(w)[0], w.alloc(bytes(64))]
    return setup


case("?GetUnProjectToWorldSpaceCache@CCamera@@QEBAXAEAUSProjectionCache@1@@Z", "void", [cache(500 + i) for i in range(100)])


def unproject(seed, public, infinite=False):
    def setup(w):
        rng.seed(seed)
        m = [number(10) for _ in range(16)]
        if infinite:
            m[3] = m[7] = m[11] = m[15] = 0.0
        matrix = w.alloc(vec(*m))
        viewport = [rng.randrange(-5, 100), rng.randrange(-5, 100), rng.randrange(1, 4000), rng.randrange(1, 2000)]
        point = [("f", f32(rng.uniform(0, 4000))), ("f", f32(rng.uniform(0, 2000))), ("f", f32(rng.uniform(0, 1)))]
        out = [w.alloc(vec(7)) for _ in range(3)]
        if public:
            return [0, *point, *viewport, *out, matrix]
        return [0, *point, matrix, w.alloc(struct.pack("<4i", *viewport)), *out]
    return setup


case("?UnProject@CCamera@@QEBAXMMMHHHHPEAM00AEBUSProjectionCache@1@@Z", "void",
     [unproject(i, True) for i in range(60)] + [unproject(1, True, True)])
case("?UnProject@CCamera@@IEBA_NMMMAEBUSProjectionCache@1@QEBHPEAM22@Z", "bool",
     [unproject(i, False) for i in range(60)] + [unproject(1, False, True)])


def frustum(seed, invert):
    def setup(w):
        rng.seed(seed)
        return [w.alloc(bytes(0x180)), camera(w)[0], int(invert)]
    return setup


case("?UpdateCullingFrustum@@YAXAEAVCCullingFrustum@@AEBVCCamera@@_N@Z", "void", [frustum(700 + i, i & 1) for i in range(80)])

SIMPLE = vec(*(float(i + 1) for i in range(37)))  # every member its own value


def simple(override=0):
    return SIMPLE[:0x24] + struct.pack("<I", override) + SIMPLE[0x28:]


case("?SetAngles@CSimpleCamera@@QEAAXAEBV?$ndAngle3@M@@@Z", "void",
     [[bytes(0x94), vec(number(4), number(4), number(4))] for _ in range(60)])
TYPES = range(4)
case("?SetFOV@CSimpleCamera@@QEAAXMW4EFOVType@1@@Z", "void", [[simple(), ("f", 0.5), t] for t in TYPES])
case("?SetFOV@CSimpleCamera@@QEAAXAEBV?$ndVec_tpl@M$01@@W4EFOVType@1@@Z", "void", [[simple(), vec(0.5, 0.25), t] for t in TYPES])
case("?SetFOVOverride@CSimpleCamera@@QEAAXAEBV?$ndVec_tpl@M$01@@W4EFOVType@1@@Z", "void", [[simple(), vec(0.5, 0.25), t] for t in TYPES])
case("?EnableFOVOverride@CSimpleCamera@@QEAAX_N@Z", "void", [[simple(), 0], [simple(1), 0], [simple(), 1]])
case("?GetFOV@CSimpleCamera@@QEBAAEBV?$ndVec_tpl@M$01@@W4EFOVType@1@@Z", "ptr", [[simple(o), t] for o in (0, 1) for t in TYPES])


def config(w, letterbox, force, override, scale=1.0, multimonitor=False):
    """CRenderConfig::ms_instance, and the device its video mode comes from."""
    c = w.alloc(bytes(0x200))
    w.write(c + 0x48, struct.pack("<IIIf", letterbox, force, override, scale))
    w.u64(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), c)
    global MODE
    MODE = bytes([0, 0, 0, multimonitor]) + bytes(28)
    return c


def video_mode(r):
    va = r.alloc(32)
    r.write(va, MODE)
    return va


WIDE = [(l, f, o, m) for l in (0, 1) for f in (0, 1) for o in (0, 1) for m in (False, True)]
VIDEO = {"?GetVideoMode@CRenderDevice@Device3D@@QEBAAEBUSVideoMode@2@XZ": video_mode}


def wide(flags, value, aspect):
    def setup(w):
        config(w, *flags[:3], multimonitor=flags[3])
        return [("f", value), ("f", aspect)]
    return setup


case("?GetAspectAdjustedFOVFromWidescreenFOV@CCameraHelper@@SAMMM@Z", "float",
     [wide(k, v, a) for k in WIDE for v in (f32(1.309), f32(0.5)) for a in (f32(16 / 9), f32(4 / 3), f32(48 / 9))])
CASES[-1]["fakes"] = VIDEO


def convert(seed):
    def setup(w):
        rng.seed(seed)
        config(w, 0, seed & 1, 0)
        _, front, up = axes()
        s = vec(*(rng.uniform(0.5, 2) for _ in range(37)))
        s = struct.pack("<I", seed % 5 == 0) + vec(0.25, f32(rng.uniform(100, 2000))) + s[12:0x24] + \
            struct.pack("<I", seed & 2) + s[0x28:0x64] + vec(*front, *up) + s[0x7C:]
        z = w.alloc(zoom()) if seed % 3 else 0
        c = control(w)
        w.u8(c + 8, 1)
        return [w.alloc(s), c, vec(*rng.choice(((1920, 1080), (1280, 1024), (5760, 1080)))), ("f", f32(rng.choice((1, 1.0667)))), z]
    return setup


case("?ConvertSceneToControlCamera@CCameraHelper@@SAXAEBVCSimpleCamera@@AEAVCControlCamera@@AEBV?$ndVec_tpl@M$01@@MPEBU?$Matrix44_tpl@M@@@Z",
     "void", [convert(900 + i) for i in range(60)])
CASES[-1]["fakes"] = VIDEO


def culling(seed, start, divisor):
    def setup(w):
        rng.seed(seed)
        return [control(w), control(w), bytes(0x34) + vec(start, divisor)]
    return setup


case("?ApplyCullingCameraAdjustments@CCameraHelper@@SAXAEAVCControlCamera@@AEBV2@AEBVCSceneRendererConfig@@@Z", "void",
     [culling(s, a, d) for s in range(20) for a, d in ((100.0, 1.0), (100.0, 4.0), (1e5, 4.0), (0.0, 0.5))])
