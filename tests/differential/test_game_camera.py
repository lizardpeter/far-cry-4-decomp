"""code/game/camera/camerapawncomponent.cpp. The camera's entity, the pawn's entity and components, the physics and the
weapon are stand-ins whose calls are compared; the pawn's own data are laid out as its accessors read them."""
import math
import random
import struct
import zlib

rng = random.Random(47)
CASES = []
NOBODY = 0xFFFFFFFFFFFFFFFF


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def vec(*xs):
    return struct.pack(f"<{len(xs)}f", *xs)


def single(fn):
    return lambda r: ("f", f32(fn(*(r.f32(i) for i in range(fn.__code__.co_argcount)))))


CRT = {"asinf": single(lambda x: math.asin(x)), "acosf": single(lambda x: math.acos(x)),
       "powf": single(lambda x, y: math.pow(x, y))}

# --- stand-ins. An entity here has its place at +0x80, its answer to IsOkToUpdate at +0x8C, and the CRC of a class name with
# the component of that class from +0x100 on.
def record(name, ints=0, floats=(), result=0):
    def fake(r):
        r.m.calls.append((name, *(r.m.canon(r.arg(i)) for i in range(ints)), *(r.f32(i) for i in floats)))
        return result
    return fake


def u32(r, va):
    return struct.unpack("<I", r.read(va, 4))[0]


def get_entity(r):
    """GetGenericEntity: hidden result, type, id. Entity ids here are the proxies' addresses."""
    r.m.calls.append(("find", u32(r, r.arg(2)), r.arg(3)))
    proxy = r.arg(3)
    r.write(proxy + 8, struct.pack("<I", u32(r, proxy + 8) + 1))
    r.write(r.arg(1), struct.pack("<Q", proxy))
    return r.arg(1)


def get_component(r):
    wanted, at = u32(r, r.arg(1)), r.arg(0) + 0x100
    r.m.calls.append(("component", r.arg(0), wanted))
    while u32(r, at):
        if u32(r, at) == wanted:
            return r.m.u64(at + 8)
        at += 16
    return 0


def get_pos(r):
    r.write(r.arg(1), r.read(r.arg(0) + 0x80, 12))
    return r.arg(1)


def place(name):
    def fake(r):
        r.m.calls.append((name, r.arg(0), r.read(r.arg(1), 12)))
        return 0
    return fake


def bind(r):
    """Takes the handle over, as the original does."""
    proxy = r.m.u64(r.arg(1))
    r.m.calls.append(("bind", r.arg(0), proxy, u32(r, r.arg(2)), *(r.arg(i) & 0xFF for i in (3, 4, 5))))
    r.write(proxy + 8, struct.pack("<I", u32(r, proxy + 8) - 1))
    return 0


def body_rotation(r):
    r.m.calls.append(("body", r.arg(0), r.arg(1) & 0xFFFFFFFF))
    r.write(r.arg(2), r.read(r.arg(0) + 0x20, 16))
    return 0


def look_at(r):
    r.m.calls.append(("look at", r.arg(0), r.read(r.arg(1), 12), r.read(r.arg(2), 16)))
    return 0


def event(r):
    e = r.arg(1)
    r.m.calls.append(("event", r.arg(0), r.read(e + 8, 4), r.read(e + 0x18, 12)))
    return 0


def ray_cast(r):
    """The hits are a list of points at the world's +0x10, their count at +8."""
    world, hits, skipped = r.arg(0), r.arg(3), r.arg(5)
    r.m.calls.append(("ray", r.read(r.arg(1), 12), r.read(r.arg(2), 12), r.read(hits, 16), r.read(r.arg(4) + 8, 8), skipped,
                      r.arg(6) & 0xFFFFFFFF))
    count = u32(r, world + 8)
    if count:
        data = r.alloc(0x38 * count)
        r.write(data, r.read(world + 0x10, 0x38 * count))
        r.write(hits, struct.pack("<QII", data, count, count << 6))
    return 0


def event_name(r):
    r.m.calls.append(("event name", r.cstr(1)))
    r.write(r.arg(0) + 8, struct.pack("<I", zlib.crc32(r.cstr(1))))
    return 0


def listener(r):
    r.m.calls.append(("listen", r.arg(0), r.arg(1), r.cstr(2)))
    return 0


GET_COMPONENT = "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z"
ON_EVENT = "?OnEvent@CEntity@@UEAAXAEBVCBaseEvent@@@Z"
LISTEN = "?AddInputListener@CTerminal@@UEAAXPEAVITerminalInputListener@@PEBD@Z"
VEC3 = "V?$ndVec_tpl@M$02@@"
FAKES = {
    "?GetGenericEntity@CEntitySystem@@QEAA?AV?$TEntityHandle@VCBaseEntity@@@@AEBVCStringID@@VEntityId@@@Z": get_entity,
    GET_COMPONENT: get_component,
    f"?GetPos@CEntity@@QEBA?A{VEC3}XZ": get_pos,
    f"?SetLocalPos@CEntity@@QEAAXAEB{VEC3}@Z": place("local pos"),
    "?SetLocalAngles@CEntity@@QEAAXAEBV?$ndAngle3@M@@@Z": place("local angles"),
    "?IsOkToUpdate@CEntity@@QEBA_NXZ": lambda r: r.read(r.arg(0) + 0x8C, 1)[0],
    "?Bind@CEntity@@QEAAXV?$TEntityHandle@VCEntity@@@@AEBVCStringID@@I_NI@Z": bind,
    "?Unbind@CEntity@@QEAA_NVEntityId@@I@Z": record("unbind", 3),
    ON_EVENT: event,
    LISTEN: listener,
    "?RemoveInputListener@CTerminalManager@@QEAA_NPEAVITerminalInputListener@@@Z": record("stop listening", 2),
    "?SetFirstPerson@CPawn@@QEAAX_N@Z": lambda r: r.m.calls.append(("first person", r.arg(0), r.arg(1) & 0xFF)),
    "?GetBodyPartRot@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$Quaternion4@M@Gear@@@Z": body_rotation,
    "?UpdateLookAt@CCameraGameComponent@@QEAAXM@Z": record("update look at", 1, (1,)),
    f"?BlendLookAnglesWithLookAt@CCameraGameComponent@@QEAAXAEB{VEC3}AEAV?$Quaternion4@M@Gear@@@Z": look_at,
    f"?RayCast@CPhysWorld@@QEAAXAEB{VEC3}0AEAV?$ndVector@USPhysRayHit@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
    "AEBVCPhysCollisionFilter@@PEBV?$ndVector@PEAVCPhysEntity@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@K@Z": ray_cast,
    "?SetEventName@CBaseEvent@@QEAAXPEBD@Z": event_name,
    "?ComputeUnderWater@CCameraHelper@@SAXAEAVCSceneCamera@@M@Z": record("water", 1, (1,)),
    "?GetFrameGameTime@CTimer@@QEBAMXZ": record("time", 1, (), ("f", 0.125)),
    "?Delete@CEntityProxy@@AEAAXXZ": record("delete proxy", 1),
}


def case(method, args, ret, inputs):
    CASES.append({"name": f"?{method}@CCameraPawnComponent@@{args}", "ret": ret, "inputs": inputs, "imports": CRT,
                  "fakes": FAKES, "note": "finite inputs"})


# --- the world
SKILLS, DESIRED, EFFECTIVE = 0x1E0, 0x400, 0x600
FLOATS = {"total": 0x58, "fov": 0x5C, "near_fov": 0x60, "current_total": 0x6C, "blend": 0x70, "cam_blend": 0x13C,
          "cam_blend_total": 0x140, "goto": 0x144, "debug_fov": 0x154, "noise_time": 0x15C, "noise_target": 0x160, "noise": 0x164}
FLAGS = {"active": 0x19, "updated": 0x1A, "separate_near": 0x108, "gone": 0x148, "noise_on": 0x158, "locked": 0x19C,
         "zoom_near": 0x1C0, "close_up": 0x1CC, "zoom_near_over": 0x1D4}
VECS = {"fractions": 0x88, "debug": 0xFC, "cam": 0x10C, "cam_angle_from": 0x118, "cam_pos": 0x124, "cam_pos_from": 0x130}


class Scene:
    def __init__(self, w, focus=True, entity=True, pawn=True, ok=True, weapon=0, shake=False, cinema=False, modifiers=(),
                 physics=False, under_water=False, bits=0, at=(100.25, -200.5, 12.75), hits=(), random_offsets=False, **c):
        self.w = w
        for name in ("CEntitySystem", "CTerminalManager"):
            w.u64(w.va(f"?ms_instance@{name}@@1PEAV1@EA"), w.alloc(bytes(0x80)))
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(16)))
        w.u64(w.va("?ms_instance@CPhysWorld@@1PEAV1@EA"), w.alloc(
            struct.pack("<QQ", 0, len(hits)) + b"".join(vec(*h) + bytes(0x2C) for h in hits)))
        config = w.alloc(bytes(0x200))
        w.f32(config + 0x54, 1.0)
        w.u64(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), config)
        self.scene_camera(under_water)

        parts = []
        if shake:
            part = w.alloc(bytes(0x520))
            w.write(part + 0x508, vec(0.01, 0.02, f32(-0.03), 0.1, 0.2, f32(0.3)))
            parts.append(("CCameraShakeAndPadRumbleComponent", part))
        if cinema:
            part = w.alloc(bytes(0x60))
            w.write(part + 0x30, vec(f32(0.05), f32(-0.04), f32(0.02)))
            w.f32(part + 0x54, f32(0.07))
            parts.append(("CCinemaCameraShakeAndPadRumbleComponent", part))
        if modifiers:
            parts.append(("CPawnBeautifierComponent", self.beautifier(modifiers)))
        if physics:
            parts.append(("CPhysComponent", w.alloc(bytes(0x400))))
        self.pawn = w.alloc(bytes(0x100))
        if pawn:
            parts.append(("CGameObject", self.pawn))
        self.pawn_proxy = self.entity(parts, ok) if entity else self.proxy(0)
        w.u64(self.pawn, w.va("??_7CPawn@@6BCGameObject@@@"))
        w.u64(self.pawn + 8, self.pawn_proxy)
        self.data = w.alloc(bytes(0x1400))
        w.u64(self.pawn + 0x70, self.data)
        w.write(self.data + 0x30, vec(f32(0.1), f32(-0.2), f32(0.3), f32(math.sqrt(1 - 0.14))))  # the body's rotation
        for container in (DESIRED, EFFECTIVE):
            w.u64(self.data + container, self.pawn)
            if random_offsets:
                w.write(self.data + container + 0xAC, vec(*(f32(rng.uniform(-0.2, 0.2)) for _ in range(25))))
        w.u8(self.data + SKILLS + 8, bits)
        self.fov(0x18, 0, 0, 1)
        self.weapon_entity(weapon)

        a = self.camera = w.alloc(bytes(i & 0x3F for i in range(0x1E0)))
        w.u64(a, w.va("??_7CCameraPawnComponent@@6B@"))
        self.camera_proxy = self.entity([], True, at)
        w.u64(a + 8, self.camera_proxy)
        w.write(a + 0x18, struct.pack("<BBBBIQ", 1, 0, 1, 0, 0x05000001, self.pawn_proxy if focus else NOBODY))
        w.write(a + 0x28, vec(10, 20, 30))
        w.write(a + 0x40, vec(0, 0, f32(math.sin(0.3)), f32(math.cos(0.3))))
        w.u64(a + 0x50, self.proxy(self.w.alloc(bytes(64))))
        w.u8(a + 0x74, 0)
        w.u64(a + 0x98, 0)
        w.u32(a + 0xA0, 0)
        w.write(a + 0xE0, bytes(16))
        w.write(a + 0x168, struct.pack("<ffIIIfff", 1.0, 0.5, 3, 1, 1, f32(0.3), 0, 0))
        w.write(a + 0x1A0, vec(100.0, -200.0, 12.0))
        w.write(a + 0x1B0, vec(0, f32(0.6), 0, f32(0.8)))
        for at_, v in ((0x1C4, 0.1), (0x1C8, 0.6), (0x1D0, 0.01), (0x1D8, 6.0), (0x64, 0.25), (0x68, 1000.0)):
            w.f32(a + at_, f32(v))
        values = {"total": 0.5, "fov": 1.309, "near_fov": 1.1345, "current_total": 1.0, "blend": 0, "cam_blend": 0,
                  "cam_blend_total": 0, "goto": 0.3, "debug_fov": 0, "noise_time": 0, "noise_target": 0, "noise": 0,
                  "updated": 1, "fractions": (0, 0, 0), "debug": (0, 0, 0), "cam": (0, 0, 0), "cam_pos": (0, 0, 0),
                  "cam_angle_from": (0, 0, 0), "cam_pos_from": (0, 0, 0), **c}
        for k in FLAGS:
            w.u8(a + FLAGS[k], int(values.pop(k, 0)))
        for k, v in values.items():
            if k in FLOATS:
                w.f32(a + FLOATS[k], f32(v))
            else:
                w.write(a + VECS[k], vec(*map(f32, v)))

    def proxy(self, entity):
        p = self.w.alloc(struct.pack("<QIIQQ", 0, 5, 0, entity, 0))
        self.w.u64(p, p)
        return p

    def entity(self, components, ok=True, at=(0, 0, 0)):
        w = self.w
        table = w.alloc(bytes(0x100))
        w.u64(table + 0x58, w.va(ON_EVENT))
        e = w.alloc(bytes(0x200))
        w.u64(e, table)
        p = self.proxy(e)
        w.u64(e + 8, p)
        w.u64(e + 0x18, p)
        w.write(e + 0x80, vec(*map(f32, at)))
        w.u8(e + 0x8C, ok)
        for i, (name, component) in enumerate(components):
            w.write(e + 0x100 + 16 * i, struct.pack("<QQ", zlib.crc32(name.encode()), component))
        return p

    def weapon_entity(self, kind):
        """0: no entity in the hands, 1: one that is no weapon, 2: a weapon."""
        w = self.w
        weapon = w.alloc(bytes(0x100))
        self.properties = w.alloc(bytes(0x400))
        w.u64(weapon + 0xA0, self.properties)
        w.write(self.properties + 0x314, vec(1, 2, 3, 4, 5, 6))
        w.u64(self.data + 0x10C0 + 0x1C0, self.entity([("CWeapon", weapon)] if kind == 2 else []) if kind else self.proxy(0))

    def beautifier(self, modifiers):
        """A map whose nodes hang in one line, each the right child of the one before."""
        w = self.w
        comp = w.alloc(bytes(0x80))
        end = comp + 0x28
        nodes = [w.alloc(bytes(0x20) + struct.pack("<I", i) + vec(*map(f32, m[:6])) + struct.pack("<If", 1, 0) +
                         vec(f32(m[6])) + bytes(0x10)) for i, m in enumerate(modifiers)]
        for i, n in enumerate(nodes):
            w.u64(n + 8, nodes[i + 1] if i + 1 < len(nodes) else 0)
            w.u64(n + 0x10, nodes[i - 1] if i else end)
        # the end node: first, last, root
        w.write(end, struct.pack("<QQQ", nodes[0], nodes[-1], nodes[0]))
        return comp

    def scene_camera(self, under_water):
        w = self.w
        info = w.va("?ms_typeInfo@CSceneCamera@@2V?$CSceneObjectTypeInfo@VCSceneCamera@@@@A")
        nodes = [w.alloc(bytes(8) + vec(*([f32(0.5)] * 42))) for _ in range(2)]
        for n in nodes:
            w.u8(n + UNDER_WATER, under_water)
        w.u64(info + 0x40, w.alloc(struct.pack("<Q", w.alloc(struct.pack("<2Q", *nodes)))))
        w.u64(info + 0x78, w.alloc(bytes(32)))

    def fov(self, at, percent, magnitude, value):
        self.w.write(self.data + SKILLS + at + 0x10, vec(*map(f32, (percent, magnitude, value))))

    def skill(self, at, data):
        self.w.write(self.data + SKILLS + at, data)


UNDER_WATER = 0xA4


def scene(then=None, **more):
    """An input: the camera of a scene, then the arguments `then` gives."""
    def setup(w):
        rng.seed(5)
        s = Scene(w, **more)
        return [s.camera, *(then(s) if then else ())]
    return setup


PAWNS = [{}, {"focus": False}, {"entity": False}, {"pawn": False}]
case("GetAttachedPawn", "AEAAPEAVCPawn@@XZ", "ptr", [scene(**p) for p in PAWNS])
case("UpdateCurrentFOV", "AEAAXXZ", "void", [scene()])
case("SetFOVNoise", "QEAAX_N@Z", "void",
     [scene(lambda s, to=to: [to], noise_on=on, noise_time=t) for on in (0, 1) for to in (0, 1) for t in (0, 1.7)])
case("UnLockPosition", "QEAAXXZ", "void", [scene(locked=1)])


def first_person(s):
    s.w.u8(s.data + 0x868, 1)
    return []


case("GotoFirstPerson", "AEAAXXZ", "void", [scene(**p) for p in PAWNS] + [scene(first_person)])
case("CancelBlend", "UEAAXXZ", "void", [scene(blend=0.5)])
case("DeActivate", "UEAAXXZ", "void", [scene(active=1)])


def terminal(s):
    table = s.w.alloc(bytes(0x40))
    s.w.u64(table + 0x10, s.w.va(LISTEN))
    return [s.w.alloc(struct.pack("<Q", table))]


case("Activate", "UEAAXPEAVITerminal@@@Z", "void",
     [scene(terminal, current_total=t, gone=1) for t in (0.2, f32(0.3), 1.0)] + [scene(lambda s: [0], gone=1)])


def focus_on(kind):
    def args(s):
        p = s.entity([("CGameObject", s.pawn)]) if kind else s.proxy(0)
        return [s.w.alloc(struct.pack("<Q", p))]
    return args


case("SetFocus", "UEAAXV?$TEntityHandle@VCEntity@@@@@Z", "void",
     [scene(focus_on(k), blend=b, **p) for k in (0, 1) for b in (0, f32(0.3), 1) for p in PAWNS[:3]])


def ironsight(on, then=()):
    def args(s):
        s.skill(0x17D, bytes([on]))
        return [s.w.alloc(vec(*t)) for t in then]
    return args


WEAPONS = [(k, i) for k in range(3) for i in (0, 1)]
case("UpdateDebugOffset", "AEAAXXZ", "void",
     [scene(ironsight(i), weapon=k, debug=(0.5, 0.25, f32(-0.1))) for k, i in WEAPONS] + [scene(focus=False)])
case("SetDebugOffset", f"QEAAXAEB{VEC3}@Z", "void", [scene(ironsight(0, [(7, 8, 9)]), weapon=2)])
case("SetDebugWeaponOffset", f"QEAAXAEB{VEC3}@Z", "void",
     [scene(ironsight(i, [(7, 8, 9)]), weapon=k) for k, i in WEAPONS] + [scene(ironsight(0, [(7, 8, 9)]), focus=False)])
case("GetDebugWeaponOffset", f"QEAA?A{VEC3}XZ", "ptr",
     [scene(ironsight(i, [(7, 8, 9)]), weapon=k) for k, i in WEAPONS] + [scene(ironsight(0, [(7, 8, 9)]), focus=False)])


def modifiers(on, now, target, dt):
    def args(s):
        s.skill(0x16C, bytes([on]))
        s.w.write(s.data + DESIRED + 0xEC, vec(*map(f32, now)))
        s.w.write(s.data + DESIRED + 0x104, vec(*map(f32, target)))
        return [("f", f32(dt)), s.pawn]
    return args


case("UpdateCameraOffsetModifiers", "AEAAXMPEAVCPawn@@@Z", "void",
     [scene(modifiers(1, n, t, dt)) for n in ((0, 0, 0), (0.1, -0.2, 0.3), (0.5, 0.5, 0.5000001))
      for t in ((0, 0, 0), (0.5, 0.5, 0.5)) for dt in (0, 0.016, 0.1, 1, -0.3, -1)] +
     [scene(modifiers(0, (1, 2, 3), (0, 0, 0), 0.1)),
      scene(modifiers(1, (0, 0, 0), (1e-7, -1e-7, 0), 0.1)), scene(modifiers(1, (0, 0, 0), (0, 0, 0.2), 0.1))])

OFFSET, OFFSET_POS, ZERO = (0.1, f32(-0.2), f32(0.3)), (f32(0.4), 0.5, f32(-0.6)), (0, 0, 0)


def offset(angles, pos, blend, dt):
    def args(s):
        s.w.write(s.data + EFFECTIVE + 0x80, vec(*map(f32, angles)))
        s.w.write(s.data + EFFECTIVE + 0xAC, vec(*map(f32, pos)))
        s.w.write(s.data + DESIRED + 0x80, vec(9, 9, 9))
        s.skill(0x15C, vec(f32(blend)))
        return [("f", f32(dt)), s.pawn]
    return args


BLENDING = dict(cam_blend_total=0.5, cam=OFFSET, cam_pos=OFFSET_POS, cam_angle_from=OFFSET, cam_pos_from=OFFSET_POS)
MODIFIERS = [(0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.5), (1, 2, 3, -0.1, -0.2, -0.3, 0.25), (1, 1, 1, 1, 1, 1, 0)]
case("UpdateCameraOffset", "AEAAXMPEAVCPawn@@@Z", "void",
     [scene(offset(a, p, b, 0.016), bits=bits) for bits in (0xF0, 0xF1) for b in (0, 0.5) for a in (OFFSET, ZERO, (0, 0, 0.1))
      for p in (OFFSET_POS, ZERO, (0, 0, 0.1))] +
     [scene(offset(OFFSET, OFFSET_POS, 0.5, dt), cam_blend=left, bits=bits, **BLENDING)
      for bits in (0, 1) for left in (0.5, 0.2, 0.01) for dt in (0, 0.01, 0.1, -0.2, 2)] +
     [scene(offset(ZERO, ZERO, 0, 0.1), cam_blend=0.4, **{**BLENDING, k: ZERO}) for k in ("cam", "cam_pos_from")] +
     [scene(offset(ZERO, ZERO, 0, 0.1), shake=a, cinema=b, modifiers=m, random_offsets=True)
      for a in (0, 1) for b in (0, 1) for m in ((), MODIFIERS[:1], MODIFIERS)])


def zoom(base, zoomed, zoomed2, dt):
    def args(s):
        for at, v in ((0x18, base), (0x78, zoomed), (0xD8, zoomed2)):
            s.fov(at, *v)
        k = s.data + SKILLS
        s.w.write(s.w.alloc(bytes(8)), bytes(8))
        return [k + 0x18, k + 0x78, k + 0xD8, ("f", f32(1.309)), s.w.alloc(vec(0)), ("f", f32(dt)), s.pawn]
    return args


OFF, HALF, FULL = (0, 0, 1), (0.5, f32(0.6), f32(0.8)), (1, 1, f32(0.5))
case("UpdateCurrentFOV", "AEAAXAEAVCPawnFOV@@00MAEAMMPEAVCPawn@@@Z", "void",
     [scene(zoom(a, b, c, 0.016), cinema=x) for a in (OFF, HALF, FULL) for b in (OFF, HALF, FULL) for c in (OFF, HALF, FULL)
      for x in (0, 1)] +
     [scene(zoom(a, b, OFF, 0.1), noise_on=on, noise=n, noise_target=t, noise_time=1.7)
      for a, b in ((OFF, OFF), (HALF, OFF), (OFF, HALF)) for on in (0, 1)
      for n in (0, 0.1, -0.1, 0.01, -0.01) for t in (0, 0.1, -0.1, 0.105, 0.005, 0.2, -0.2)] +
     # one step reaches the target exactly
     [scene(zoom(OFF, OFF, OFF, 1), noise_on=1, noise=0.25, noise_target=t) for t in (f32(0.25 - f32(0.15)), f32(0.25 + f32(0.15)))])


def update(dt=0.016, percent=0.0, near=False, offset_pos=(0, 0, 0)):
    def args(s):
        s.fov(0x78, percent, percent, 0.8)
        s.fov(0xA8, percent, percent, 0.7)
        s.fov(0xD8, percent, percent, 0.4)
        s.fov(0x108, percent, percent, 0.3)
        s.fov(0x48, percent, percent, 0.9)
        s.skill(0x138, struct.pack("<If", near, f32(0.95)))
        s.w.write(s.data + EFFECTIVE + 0x80, vec(f32(0.02), f32(-0.05), f32(0.03)))
        s.w.write(s.data + EFFECTIVE + 0xAC, vec(*map(f32, offset_pos)))
        return [("f", f32(dt)), 2]
    return args


FAR = (12345.678, -8000.123, 432.1)
case("Update", "UEAAXMW4EEntityUpdateFlags@@@Z", "void",
     [scene(update(), **p) for p in PAWNS + [{"updated": 0}, {"ok": False}]] +
     [scene(update(offset_pos=o), at=at, fractions=f) for o in (ZERO, (0.1, 0.9, -0.4), (0, 0, -1.7))
      for at in ((100.25, -200.5, 12.75), FAR) for f in (ZERO, (0.001, -0.002, 0.0005), (0.3, 0.6, 0.9))] +
     [scene(update(), active=1, blend=b, gone=g, at=FAR) for b in (0, 0.5, 0.31, 0.2) for g in (0, 1)] +
     [scene(update(offset_pos=(0.1, 0.9, -0.4)), locked=1, physics=p, hits=h)
      for p in (0, 1) for h in ((), [(100.5, -199.5, 12.5)], [(100.5, -199.5, 12.5), (1, 2, 3)])] +
     [scene(update(percent=0.5, near=n), separate_near=s, debug_fov=d, under_water=u, bits=b)
      for n in (0, 1) for s in (0, 1) for d in (0, 0.5) for u, b in ((0, 0x0A), (1, 2))] +
     [scene(update(), zoom_near=z, zoom_near_over=o, close_up=c) for z in (0, 1) for o in (0, 1) for c in (0, 1)] +
     [scene(update(dt=0.05), weapon=2, shake=1, cinema=1, modifiers=MODIFIERS, random_offsets=True)])


# --- code/game/camera/cameragamecomponent.cpp
def body_position(r):
    r.m.calls.append(("body position", r.arg(0), r.arg(1) & 0xFFFFFFFF))
    r.write(r.arg(2), r.read(r.arg(0) + 0x40, 12))
    return 0


def look_ats(s, items):
    """Each: (entity, position, looks at something, weight, target weight, time left, start weight)."""
    blocks = []
    for entity, pos, on, *floats in items:
        b = s.w.alloc(struct.pack("<Q", entity) + vec(*map(f32, pos)) + struct.pack("<I", on) + vec(*map(f32, floats)))
        blocks.append(b)
    data = s.w.alloc(struct.pack(f"<{len(blocks)}Q", *blocks) + bytes(8 * (8 - len(blocks))))
    s.w.write(s.camera + 0xE0, struct.pack("<QII", data if blocks else 0, len(blocks), (8 << 6) if blocks else 1))


def looking(items, *args, then=None):
    def more(s):
        s.w.write(s.data + 0x50, vec(5, -7, 2))
        look_ats(s, [(({None: NOBODY, "pawn": s.pawn_proxy, "thing": s.camera_proxy, "gone": s.proxy(0)}[i[0]]), *i[1:])
                     for i in items])
        return [*args, *(then(s) if then else ())]
    return scene(more)


def game_case(method, args, inputs):
    fakes = {k: v for k, v in FAKES.items() if "CCameraGameComponent@@QEAAX" not in k}
    fakes["?GetBodyPartPos@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z"] = body_position
    fakes["?SetFocus@CCameraComponent@@UEAAXV?$TEntityHandle@VCEntity@@@@@Z"] = focus_camera
    CASES.append({"name": f"?{method}@CCameraGameComponent@@{args}", "ret": "void", "inputs": inputs, "imports": CRT,
                  "fakes": fakes, "note": "finite inputs"})


def focus_camera(r):
    proxy = r.m.u64(r.arg(1))
    r.m.calls.append(("focus", r.arg(0), proxy, u32(r, proxy + 8)))
    r.write(proxy + 8, struct.pack("<I", u32(r, proxy + 8) - 1))
    return 0


THERE = (3, 4, 5)
ON = (None, THERE, 1, 0.5, 1, 0.5, 0.25)
LEAVING = (None, THERE, 1, 0.5, 0, 0.1, 1)
BACK = (None, (0, 0, 0), 0, 0.5, 1, 0.1, 0)
DONE = (None, THERE, 1, 1, 1, 0, 0)
LISTS = [(), (ON,), (BACK,), (LEAVING, BACK), (DONE, LEAVING, ON), (LEAVING, LEAVING, ON, LEAVING), (ON, DONE, BACK), (LEAVING,),
         ((None, THERE, 0, 0.5, 0.75, 0.1, 0), ON)]
game_case("StopLookAt", "QEAAXXZ", [looking(i) for i in LISTS])
game_case("UpdateLookAt", "QEAAXM@Z", [looking(i, ("f", f32(dt))) for i in LISTS for dt in (0, 0.016, 0.1, 0.5, 3)])
game_case("SetFocus", "UEAAXV?$TEntityHandle@VCEntity@@@@@Z",
          [looking(i, then=lambda s, r=r: [s.w.alloc(struct.pack("<Q", s.pawn_proxy))]) for i in LISTS for r in (0,)])


def seen_from(origin, quat):
    return lambda s: [s.w.alloc(vec(*map(f32, origin))), s.w.alloc(vec(*map(f32, quat)))]


QUATS = [(0, 0, 0, 1), (0.5, 0.5, 0.5, 0.5), (-0.1, 0.2, -0.3, -math.sqrt(0.86)), (0, 0, 0.6, -0.8)]
SIDE = (None, (-3, 1, -2), 1, 0.25, 0, 0.1, 1)
SELF = (None, (0, 0, 0), 0, 0.75, 1, 0.1, 0)
TARGETS = [(w, THERE, 1, 0.5, 1, 0.5, 0) for w in ("pawn", "thing", "gone")]
game_case("BlendLookAnglesWithLookAt", "QEAAXAEBV?$ndVec_tpl@M$02@@AEAV?$Quaternion4@M@Gear@@@Z",
          [looking(i, then=seen_from((1, 2, 3), q)) for q in QUATS
           for i in ((), (ON,), (SELF,), (SIDE, SELF), (SELF, SIDE, ON), *((t, SELF) for t in TARGETS))] +
          # straight up, down, along each axis
          [looking((DONE,), then=seen_from(o, QUATS[0])) for o in ((3, 4, 1), (3, 4, 9), (1, 4, 5), (9, 4, 5), (3, 1, 5), (3, 9, 5))])
game_case("AddNoLookAt", "AEAAPEAUSLookAt@1@XZ", [looking(i) for i in LISTS[:3]])


# --- code/game/camera/camerashakeandrumblecomponent.cpp
def curve(r):
    """A stand-in curve: its slope times the time."""
    r.m.calls.append(("curve", r.arg(0), r.f32(1)))
    return "f", f32(struct.unpack("<f", r.read(r.arg(0), 4))[0] * r.f32(1))


def shakes(*running, missing=None, times=(0.5, 0.25, 1.0), duration=None):
    """The component with three queued events, of random curves. `missing` takes a part of every other curve away."""
    def setup(w):
        rng.seed(6)
        c = w.alloc(bytes([0x5A]) * 0x540)
        for e in range(3):
            q = c + 0x20 + e * 0x188
            for i in range(11):
                at = q + i * 0x20
                obj = w.alloc(vec(f32(rng.uniform(-2, 2))))
                holder = w.alloc(struct.pack("<Q", 0 if missing == "curve" and i & 1 else obj))
                w.write(at, struct.pack("<IffIQQ", e & 1, f32(times[e]), f32(duration or rng.uniform(0, 1.2)), 0,
                                        0 if missing == "resource" and i & 1 else 1, 0 if missing == "holder" and i & 1 else holder))
            w.u8(q + 0x170, running[e])
            w.f32(q + 0x180, f32(rng.uniform(-1, 1)))
        return [c]
    return setup


def one_event(dt, duration=None):
    def setup(w):
        return [shakes(1, 1, 1, times=(0.5, 0.5, 0.5), duration=duration)(w)[0] + 0x20, ("f", f32(dt))]
    return setup


for method, inputs in (
        ("UpdateCameraMovement@CCameraShakeAndPadRumbleComponent@@AEAAXXZ",
         [shakes(a, b, c) for a in (0, 1) for b in (0, 1) for c in (0, 1)] +
         [shakes(1, 1, 1, missing=m) for m in ("curve", "resource", "holder")] + [shakes(1, 1, 1, times=(-0.1, 0, 0.1))]),
        ("AdvanceTime@SQueuedShakeAndRumbleEvents@CCameraShakeAndPadRumbleComponent@@QEAAXM@Z",
         [one_event(dt) for dt in (0, 0.016, 0.3, 0.7, 5)] + [one_event(0.5, d) for d in (1, 0.75)])):
    CASES.append({"name": "?" + method, "ret": "void", "inputs": inputs, "fakes": {"?GetValue@CCurveObj@@QEBAMM@Z": curve},
                  "note": "finite inputs"})
