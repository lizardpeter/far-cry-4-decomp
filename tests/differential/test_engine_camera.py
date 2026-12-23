"""code/engine/entity/component/cameracomponent.cpp. Scene cameras are real objects in CSceneCamera's container; entities,
terminals, the timer and the water are stand-ins whose calls are compared."""
import math
import random
import struct

rng = random.Random(46)
CASES = []
INVALID = 0xFFFFFFFFFFFFFFFF


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def vec(*xs):
    return struct.pack(f"<{len(xs)}f", *xs)


def single(fn):
    return lambda r: ("f", f32(fn(*(r.f32(i) for i in range(fn.__code__.co_argcount)))))


CRT = {"powf": single(lambda x, y: math.pow(x, y)), "acosf": single(lambda x: math.acos(x)),
       "asinf": single(lambda x: math.asin(x))}


def record(name, ints=0, floats=(), result=0):
    """A stand-in that logs its integer arguments and the float arguments at the given places."""
    def fake(r):
        r.m.calls.append((name, *(r.m.canon(r.arg(i)) for i in range(ints)), *(r.f32(i) for i in floats)))
        return result
    return fake


FAKES = {
    "?ComputeUnderWater@CCameraHelper@@SAXAEAVCSceneCamera@@M@Z": record("water", 1, (1,)),
    "?GetFrameGameTime@CTimer@@QEBAMXZ": record("time", 1, (), ("f", 0.125)),
    "?OnCameraUnloaded@CTerminalManager@@QEAA_NPEAVCCameraComponent@@@Z": record("unloaded", 2),
    "?Delete@CEntityProxy@@AEAAXXZ": record("delete proxy", 1),
}


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": CRT, "fakes": {**FAKES, **more}, "note": "finite inputs"})


def scene_cameras(w, *cameras):
    """The container's originals, all changed already this frame, so that ModifyOriginal returns them as they are."""
    info = w.va("?ms_typeInfo@CSceneCamera@@2V?$CSceneObjectTypeInfo@VCSceneCamera@@@@A")
    nodes = [w.alloc(c) for c in cameras]
    w.u64(info + 0x30 + 0x10, w.alloc(struct.pack("<Q", w.alloc(struct.pack(f"<{len(nodes)}Q", *nodes)))))
    w.u64(info + 0x30 + 0x48, w.alloc(bytes(16 * len(nodes))))
    return nodes


def scene_camera():
    return bytes(8) + vec(*(f32(rng.uniform(0.1, 2)) for _ in range(42)))


def proxy(w, entity=0, refs=5, ident=0x1234567800000001):
    return w.alloc(struct.pack("<QIIQQ", ident, refs, 0, entity, 0))


def config(w, scale):
    c = w.alloc(bytes(0x200))
    w.f32(c + 0x54, scale)
    w.u64(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), c)


def component(w, handle=0, previous=None, power=0, **floats):
    c = w.alloc(bytes(i & 0x7F for i in range(0xB0)))
    w.u64(c, w.va("??_7CCameraComponent@@6B@"))
    w.u64(c + 8, proxy(w))
    w.write(c + 0x18, struct.pack("<BBBBIQ", 1, 0, 1, 0, handle, 77))
    w.write(c + 0x28, vec(10, 20, 30))
    w.write(c + 0x40, vec(0, 0, f32(math.sin(0.3)), f32(math.cos(0.3))))
    w.u64(c + 0x50, previous if previous is not None else proxy(w))
    at = {"total": 0x58, "fov": 0x5C, "near_fov": 0x60, "near": 0x64, "far": 0x68, "current_total": 0x6C, "blend": 0x70,
          "over": 0x78, "near_over": 0x7C, "over_time": 0x80, "over_delta": 0x84}
    values = {"total": 0.5, "fov": f32(1.309), "near_fov": f32(1.1345), "near": 0.25, "far": 1000.0, "current_total": 1.0,
              "blend": 0.0, "over": f32(0.7), "near_over": f32(0.6), "over_time": f32(0.3), "over_delta": 0.0, **floats}
    for k, v in values.items():
        w.f32(c + at[k], f32(v))
    w.u8(c + 0x74, 0)
    w.u64(c + 0x98, 0)
    w.u32(c + 0xA0, power)
    return c


def update(on, delta, dt, power, scale):
    def setup(w):
        rng.seed(1)
        scene_cameras(w, scene_camera(), scene_camera())
        config(w, scale)
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(16)))
        c = component(w, 0x05000001, power=power, over_delta=delta)
        w.u8(c + 0x74, on)
        return [c, ("f", dt), 2]
    return setup


case("?Update@CCameraComponent@@UEAAXMW4EEntityUpdateFlags@@@Z", "void",
     [update(on, f32(d), f32(dt), p, f32(s)) for on in (0, 1) for d in (0.0, 0.1, 0.29, 0.3) for dt in (0.0, 0.016, 0.05, 0.5)
      for p in (0, 1, 3) for s in (1.0, 1.2)])


def blend(left, total, power, dt, turn, entity=True, null=0, before=None):
    def setup(w):
        rng.seed(2)
        c = component(w, previous=proxy(w, w.alloc(bytes(64)) if entity else 0), blend=left, current_total=total, power=power)
        if before:
            w.write(c + 0x40, vec(*before))
        return [c, 0 if null & 1 else w.alloc(vec(-5, f32(7.7), 1000)), 0 if null & 2 else w.alloc(vec(*turn)), ("f", dt)]
    return setup


TURNS = [(0, 0, f32(0.6)), (0, 0, 0), (1, f32(0.2), 3), (f32(-1.2), 0, -2), (0, 0, f32(math.pi)), (f32(0.3), f32(0.1), f32(6.2))]
case("?BlendWithPreviousCamera@CCameraComponent@@QEAAXPEAV?$ndVec_tpl@M$02@@PEAV?$ndAngle3@M@@M@Z", "void",
     [blend(f32(l), 1.0, p, f32(0.016), t) for l in (0.0, -0.5, 1.0, 0.75, 0.2, 0.001) for p in (0, 1, 2) for t in TURNS] +
     [blend(0.5, 1.0, 0, f32(0.1), TURNS[2], entity, null) for entity in (False, True) for null in range(4)] +
     # the same rotation, its negative (the other quaternion for it), one within the tolerance, and one out of it
     [blend(0.5, 1.0, 0, f32(0.1), (0, 0, 0), before=q) for q in ((0, 0, 0, 1), (0, 0, 0, -1), (0, 0, 0, f32(0.99999994)),
                                                                  (0, 0, f32(0.01), f32(0.99995)), (0, 1, 0, 0))])


def plain(*args, **floats):
    def setup(w):
        return [component(w, **floats), *args]
    return setup


for name in ("EnableFOVOverride", "EnableFOVOverrideWithMomentum"):
    case(f"?{name}@CCameraComponent@@QEAAX_NM@Z", "void",
         [plain(on, ("f", f32(t)), over_delta=0.1) for on in (0, 1) for t in (0.0, 5e-7, 1e-6, 2e-6, 0.6, -1.0)])
case("?SetFOVOverride@CCameraComponent@@QEAAXMM@Z", "void", [plain(("f", 0.5), ("f", 0.25))])
case("?DeActivate@CCameraComponent@@UEAAXXZ", "void", [plain()])
case("?CancelBlend@CCameraComponent@@UEAAXXZ", "void", [plain(blend=0.5)])
case("?ReSetBlendTime@CCameraComponent@@QEAAXXZ", "void", [plain(total=0.7)])
case("?SetSmoothStepFactor@CCameraComponent@@QEAAXK@Z", "void", [plain(7)])
for name, member in (("GetFOVInDeg", "fov"), ("GetNearFOVInDeg", "near_fov")):
    case(f"?{name}@CCameraComponent@@AEBAMXZ", "float", [plain(**{member: v}) for v in (0.0, 0.5, 1.309, 3.0)])
for name in ("SetFOVInDeg", "SetNearFOVInDeg"):
    case(f"?{name}@CCameraComponent@@AEAAXM@Z", "void", [plain(("f", v)) for v in (0.0, 65.0, 75.0, -1.0)])


def terminals(present):
    def setup(w):
        if present:
            w.u64(w.va("?ms_instance@CTerminalManager@@1PEAV1@EA"), w.alloc(bytes(0x80)))
        return [component(w)]
    return setup


case("?UnloadAsynchData@CCameraComponent@@UEAAXXZ", "void", [terminals(False), terminals(True)])


def switch(count, missing=()):
    def setup(w):
        manager = w.alloc(bytes(0x80))
        w.u32(manager + 0x10, count)
        w.u64(w.va("?ms_instance@CTerminalManager@@1PEAV1@EA"), manager)
        w.u32(manager + 0x40, sum(1 << i for i in missing))
        return [component(w), w.alloc(bytes(0x20))]
    return setup


def get_terminal(r):
    r.m.calls.append(("terminal", r.arg(1) & 0xFFFFFFFF))
    missing = struct.unpack("<I", r.read(r.arg(0) + 0x40, 4))[0]
    return 0 if missing >> (r.arg(1) & 31) & 1 else r.arg(0) + 0x50 + (r.arg(1) & 31)


def set_camera(r):
    """Takes the handle over, as the original does."""
    handle = r.m.u64(r.arg(1))
    refs = struct.unpack("<I", r.read(handle + 8, 4))[0]
    r.m.calls.append(("set camera", r.arg(0), handle, refs, r.arg(2) & 0xFF))
    r.write(handle + 8, struct.pack("<I", refs - 1))
    return 0


case("?OnSwitchToEvent@CCameraComponent@@QEAA_NAEBVCBaseEvent@@@Z", "bool", [switch(0), switch(1), switch(3), switch(3, (0, 1))],
     **{"?GetTerminal@CTerminalManager@@QEAAPEAVCTerminal@@I@Z": get_terminal,
        "?SetCamera@CTerminal@@QEAAXV?$TEntityHandle@VCEntity@@@@_N@Z": set_camera})


def with_scene(*args, handle=0x02000001):
    def setup(w):
        rng.seed(3)
        scene_cameras(w, scene_camera(), scene_camera())
        return [component(w, handle, current_total=0.75, fov=0.9), *args]
    return setup


case("?Activate@CCameraComponent@@UEAAXPEAVITerminal@@@Z", "void", [with_scene(0x1234), with_scene(0, handle=0)])
case("?UpdateSceneCamera@CCameraComponent@@AEAAXXZ", "void", [with_scene()])
case("?ModifySceneCamera@CCameraComponent@@QEAAAEAVCSceneCamera@@XZ", "ptr", [with_scene(), with_scene(handle=0)])
case("?ReadSceneCamera@CCameraComponent@@QEBAAEBVCSceneCamera@@XZ", "ptr", [with_scene(), with_scene(handle=0)])


def focus(refs):
    def setup(w):
        return [component(w), w.alloc(struct.pack("<Q", proxy(w, refs=refs, ident=0xABCDEF0123)))]
    return setup


case("?SetFocus@CCameraComponent@@UEAAXV?$TEntityHandle@VCEntity@@@@@Z", "void", [focus(1), focus(2)])


def move(ignored):
    def setup(w):
        c = component(w)
        return [c, w.alloc(bytes(0x20) + struct.pack("<Q", c if ignored else c + 8))]
    return setup


case("?OnEntityMove@CCameraComponent@@QEAA_NAEBVCEntityMoveEvent@@@Z", "bool", [move(False), move(True)])


def previous(kind, refs=3, old_refs=1):
    def setup(w):
        rng.seed(4)
        scene_cameras(w, scene_camera(), scene_camera(), scene_camera())
        entity = w.alloc(bytes(0x40)) if kind else 0
        if kind == 2:
            w.u64(entity + 0x20, component(w, 0x01000002))
        c = component(w, 1, previous=proxy(w, refs=old_refs))
        return [c, w.alloc(struct.pack("<Q", proxy(w, entity, refs)))]
    return setup


def get_component(r):
    """The component an entity here holds in its last words, whatever type is asked for; the type is logged."""
    r.m.calls.append(("component", r.arg(0), struct.unpack("<I", r.read(r.arg(1), 4))[0]))
    return r.m.u64(r.arg(0) + 0x20)


case("?SetPreviousCamera@CCameraComponent@@QEAAXV?$TEntityHandle@VCEntity@@@@@Z", "void",
     [previous(k, r, o) for k in range(3) for r, o in ((3, 1), (1, 2))],
     **{"?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": get_component})
