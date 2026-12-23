"""code/game/pawn/pawninputlistener.cpp, code/game/gamerprofile/gamerprofile.cpp: from the look action to the angles"""
import math
import random
import struct

rng = random.Random(3)
SLOW = 0x5FF100  # CSlowMotionManager's virtual function, on the harness's sentinel page
CASES = []
LISTENER = "@CPawnInputListener@@"


def f32(d, offset, *values):
    struct.pack_into(f"<{len(values)}f", d, offset, *values)


# the stand-ins find their answers in these blocks: weapon, cover component, flags
WORLD = 0x5FF800


def world_qword(i):
    return lambda r: r.m.u64(WORLD + 8 * i)


def recorded(name, i, *widths):
    def fn(r):
        r.m.calls.append((name, *(r.arg(n) & ((1 << 8 * k) - 1) for n, k in enumerate(widths))))
        return r.m.u64(WORLD + 8 * i)
    return fn


def follow(r):
    r.m.calls.append(("FollowEnemy", r.f32(1), r.read(r.arg(2), 12)))
    x, y, z = struct.unpack("<3f", r.read(r.arg(2), 12))
    r.write(r.arg(2), struct.pack("<3f", x + 4.0, y - 0.5, z - 7.0))


def get_component(r):
    r.m.calls.append(("GetComponent", r.arg(0), r.read(r.arg(1), 4)))
    return r.m.u64(WORLD + 24)


FAKES = {"?GetInventoryView@CPawn@@QEAAPEAVCInventoryViewPawn@@XZ": recorded("GetInventoryView", 0, 8),
         "?GetEquippedWeapon@CInventoryViewPawn@@QEBAPEAVCWeapon@@XZ": recorded("GetEquippedWeapon", 1, 8),
         "?GetCurrentMountedWeapon@CMountedWeapon@@SAPEAV1@PEAVCPawn@@@Z": recorded("GetCurrentMountedWeapon", 2, 8),
         "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": get_component,
         "?IsBehindCover@CPawn@@QEBA_NXZ": recorded("IsBehindCover", 4, 8),
         "?GetClassHierarchyInfo@CPawnFirstPersonCoverComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": world_qword(5),
         "?GetInvalidProxy@CEntityProxy@@SAPEAV1@XZ": world_qword(6),
         f"?FollowEnemy{LISTENER}AEAAXMAEAV?$ndAngle3@M@@@Z": follow,
         "?Delete@CEntityProxy@@AEAAXXZ": recorded("Delete", 7, 8),
         SLOW: lambda r: ("f", struct.unpack("<f", r.read(r.arg(0) + 8, 4))[0])}
IMPORTS = {"fmodf": lambda r: ("f", math.fmod(r.f32(0), r.f32(1))), "sqrtf": lambda r: ("f", math.sqrt(r.f32(0)))}


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "fakes": FAKES, "imports": IMPORTS})


def scene(w, look=(0.0, 0.0), last=(0.0, 0.0), accelerated=(0.0, 0.0), mouse=1, follow=0, flags=(0, 0, 0), locked=0,
          sprint_locked=0, pov=(0.0, 0.0), pov_on=0, angles=(0.1, 0.2, 0.3), intuition=0.0, wheels=(0, 0, 0),
          skill_flags=0, helper=0, iron=0, recoil=None, mounted=0, cover=None, config=1, invert=(0, 0, 0, 0), slowmo=1.0,
          slow=None, refs=2):
    """A CPawnInputListener with its pawn: pitch and yaw input in `look` and `last`"""
    skills, body, desired, effective = bytearray(0x210), bytearray(0x1D0), bytearray(0x200), bytearray(0x200)
    skills[9], skills[0x80], skills[0x17D] = skill_flags, helper, iron
    f32(skills, 0x18C, 0.6, 0.4)
    f32(skills, 0x1A0, intuition)
    skills[0x1EC:0x1EF] = bytes(wheels)
    f32(body, 0x78, 0.9)
    f32(body, 0xC4, 0.35)
    f32(effective, 0x8C, *angles)
    f32(desired, 0x8C, 9.0, 9.0, 9.0)
    data = bytearray(0x800)
    data[0x10:0x1E0], data[0x1E0:0x3F0], data[0x400:0x600], data[0x600:0x800] = body, skills, desired, effective
    proxy = w.alloc(struct.pack("<QI4xQ", 5, 3, 0x777000))
    pawn = bytearray(0x80)
    struct.pack_into("<Q", pawn, 8, proxy)
    struct.pack_into("<Q", pawn, 0x70, w.alloc(bytes(data)))
    pawn = w.alloc(bytes(pawn))

    weapon = 0
    if recoil is not None:
        info = struct.pack("<4fB3x4f4xQQ", recoil, 0.1, 0.2, 0.3, 1, 0.4, 0.5, 0.6, 0.7, 11, 12)
        weapon = w.alloc(bytes(0xA0) + struct.pack("<Q", w.alloc(bytes(0x88) + info + bytes(0x60))))
    component = 0 if cover is None else w.alloc(bytes(0x5A0) + bytes([cover]) + bytes(15))
    w.write(WORLD, struct.pack("<8Q", 0x4000, weapon, mounted, component, cover is not None,
                               w.alloc(struct.pack("<QQ4I", 0, 2, 0xA, 0xB, 0xC, 0xD)),
                               w.alloc(struct.pack("<QI4xQ", 2**64 - 1, 50, 0)), 0))
    timer = bytearray(0xB0)
    struct.pack_into("<d", timer, 0x60, slowmo)
    w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(timer)))
    w.u64(w.va("?ms_instance@IGameModeManager@@1PEAV1@EA"), w.alloc(bytes(0xB0) + bytes([slow is not None]) + bytes(15)))
    vtable = w.alloc(bytes(0xF0) + struct.pack("<Q", SLOW))
    w.u64(w.va("?ms_currentGameModeInstance@CSlowMotionManager@@0PEAV1@EA"),
          w.alloc(struct.pack("<Qf4x", vtable, slow)) if slow else 0)
    settings = bytearray(0x100)
    f32(settings, 0x74, 1.1, 1.2, 1.3)
    f32(settings, 0x90, 0.85)
    struct.pack_into("<I", settings, 0x88, invert[0])
    struct.pack_into("<II", settings, 0x94, *invert[1:3])

    d = bytearray(0x1B8)
    f32(d, 0xAC, *last)
    f32(d, 0xB4, *accelerated)
    struct.pack_into("<BBBBBBB", d, 0xE6, 0, locked, mouse, *flags, follow)
    f32(d, 0x104, *look)
    d[0x10C] = sprint_locked
    f32(d, 0x124, *pov)
    d[0x12C] = pov_on
    f32(d, 0x140, 1.0, 2.0, 3.0)
    struct.pack_into("<Q", d, 0x178, w.alloc(struct.pack("<QI4xQ", 6, refs, 0x888000)))
    struct.pack_into("<QQ", d, 0x188, pawn, w.alloc(bytes(settings)) if config else 0)
    return w.alloc(bytes(d))


def update(dt=0.0166, **kw):
    return lambda w: [scene(w, **kw), ("f", dt)]


def some(scale=1.0):
    return tuple(rng.uniform(-scale, scale) for _ in range(2))


LOOKS = [(0.0, 0.0), (0.001, 0.0), (0.0, -0.002), (-0.01, 0.01), (0.5, 0.5), (1.0, -1.0), (-1.0, 1.0), (3.0, 40.0)]
case(f"?UpdateLook{LISTENER}AEAAXM@Z", "void", [
    update(dt, look=k, mouse=m, last=la) for k in LOOKS for m in (0, 1) for dt in (0.0166, 0.001, 0.1)
    for la in ((0.0, 0.0), (0.5, 0.5))] + [
    update(look=some(), mouse=m, last=some(), angles=(rng.uniform(-4, 4), rng.uniform(-9, 9), rng.uniform(-9, 9)))
    for m in (0, 1) for _ in range(60)] + [
    update(look=(-0.01, 0.02), mouse=m, slowmo=s, intuition=i, slow=x) for m in (0, 1) for s in (0.0, 0.3, 1.0, 2.0)
    for i in (0.0, 0.5, -0.5) for x in (None, 0.0, 0.7)] + [
    update(look=(p, 0.01), recoil=r) for p in (-0.01, 0.01, 0.0, -0.0001) for r in (0.0, 0.001, 0.1, -0.1, 5e-7, 1.5e-6)] + [
    update(look=(-0.01, 0.01), wheels=x, recoil=0.1) for x in ((1, 0, 0), (0, 1, 0), (0, 0, 1))] + [
    update(look=(-0.01, 0.01), follow=1), update(look=(-0.01, 0.01), refs=1),
    *(update(angles=(a, a, a)) for a in (math.pi, -math.pi, 6.2831855, -6.2831855, 3.1415925, 100.0, -100.0))])

AXES = [(0.0, 0.0), (0.2, -0.3), (-0.2, 0.3), (0.05, 0.5), (0.5, 0.05), (0.0, 0.4), (0.4, 0.0), (1.0, 1.0), (-1.0, -1.0)]


def look(axes, used=2, **kw):
    return lambda w: [scene(w, look=(7.0, 8.0), **kw), struct.pack("<6fI", *axes, 5.0, 0.0, 0.0, 0.0, used), 0]


OPTIONS = [dict(), dict(config=0), dict(helper=1), dict(skill_flags=1), dict(skill_flags=1, sprint_locked=1), dict(cover=0),
           dict(cover=1), dict(cover=1, iron=1), dict(mounted=5), dict(flags=(1, 0, 0)), dict(flags=(0, 1, 0)),
           dict(flags=(0, 0, 1)), dict(locked=1), dict(pov_on=1), dict(pov_on=1, pov=(0.0, 1.0)),
           dict(pov_on=1, pov=(1.0, 0.0)), dict(invert=(1, 0, 0, 0)), dict(invert=(0, 1, 0, 0)), dict(invert=(0, 0, 1, 0))]
case(f"?ProcessLook{LISTENER}AEAAXAEBVCInputAxisValue@@AEAUSContext@ITerminalInputListener@@@Z", "void", [
    look(a, mouse=m, **o) for a in AXES for m in (0, 1) for o in OPTIONS] + [look(AXES[1], used=n) for n in (0, 1, 3)])
case(f"?ProcessLookPOV{LISTENER}AEAAXAEBVCInputAxisValue@@@Z", "void", [
    (lambda w, a=a, n=n: look(a, used=n)(w)[:2]) for a in AXES for n in range(4)])


def accel(values, last, params):
    return lambda w: [scene(w, accelerated=last), struct.pack("<f", values[0]), struct.pack("<f", values[1]),
                      *(("f", p) for p in params)]


ACCELS = [(2.0, 3.0, 4.0, 5.0, 0.0166), (100.0, 100.0, 100.0, 100.0, 0.1), (0.0, 0.0, 0.0, 0.0, 0.0166),
          (1.0, 50.0, 50.0, 1.0, 0.0166)]
case(f"?ApplyAimingAccelDecel{LISTENER}AEAAXAEAM0MMMMM@Z", "void", [
    accel(v, la, p) for v in [*LOOKS, (1e-5, -1e-5), (1.1e-5, 1.0)] for la in ((0.0, 0.0), (0.5, -0.5), (-0.5, 0.5))
    for p in ACCELS] + [accel(some(), some(), rng.choice(ACCELS)) for _ in range(100)])


# --- the options menu's scales
def profile(value):
    return lambda w: w.alloc(bytes(0xB8) + struct.pack("<Q", w.alloc(struct.pack("<f", value) * 0x40)))


SCALES = [0.0, 0.2, 0.199, 1.0, 1.3, 1.6, 1.7, 2.1, 3.99, 4.0, 4.1, 1000.0] + [rng.uniform(0, 5) for _ in range(40)]
for name in ("LookSensitivityScale", "MouseLookSensitivityScale", "MouseAcceleration"):
    case(f"?Get{name}@CGamerProfile@@QEBAKXZ", "u32", [(lambda w, v=v: [profile(v)(w)]) for v in SCALES])
    case(f"?Set{name}@CGamerProfile@@QEAAXK@Z", "void", [
        (lambda w, v=v: [profile(9.0)(w), v]) for v in (*range(102), 1000, 0xFFFFFFFF)])
