"""code/game/pawn/beautifiers/pawnbeautifierfirst.cpp: from the angles a player wants to the ones they get"""
import math
import random
import struct

import test_game_look as look
from test_game_look import WORLD, recorded, world_qword

rng = random.Random(7)
CASES = []
SELF = "@CPawnBeautifierFirst@@"
AIR, MONITOR, INFO, CURVE = (0x5FF120 + 0x10 * i for i in range(4))


def floats(*values):
    return struct.pack(f"<{len(values)}f", *values)


def component(r):  # by the id asked for: the character's physics
    r.m.calls.append(("GetComponent", r.arg(0), r.read(r.arg(1), 4)))
    return r.m.u64(WORLD + 24)


def out_vector(offset):
    def fn(r):
        r.write(r.arg(2), r.read(WORLD + offset, 12))
        return 0
    return fn


def blend(name, integers, scalars):
    def fn(r):
        r.m.calls.append((name, *(r.arg(i) for i in range(integers)), *(r.f32(i) for i in range(3, 3 + scalars))))
    return fn


FAKES = {
    "?GetTerminalFocusedOnEntity@CTerminalManager@@QEAAPEAVCTerminal@@VEntityId@@@Z": recorded("Terminal", 0, 8, 8),
    "?GetEquippedWeapon@CInventoryViewPawn@@QEBAPEAVCWeapon@@XZ": world_qword(1),
    "?GetInventoryView@CPawn@@QEAAPEAVCInventoryViewPawn@@XZ": world_qword(2),
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": component,
    "?GetClassHierarchyInfo@CCharacterPhysComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": world_qword(4),
    "?GetClassHierarchyInfo@CCameraPawnComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": world_qword(4),
    "?GetSittingOnVehicle@CCharacterPhysComponent@@QEBAKXZ": world_qword(5),
    "?GetCamera@CTerminalCameraMonitor@@QEAAPEAVCCameraComponent@@XZ": recorded("GetCamera", 6, 8),
    "?GetInputListener@CPawn@@QEAAAEAVCPawnInputListener@@XZ": world_qword(7),
    "?GetProceduralSway@CPawn@@QEAAAEAVCProceduralSway@@XZ": world_qword(8),
    "?GetDistanceToGround@CPawn@@QEBAMXZ": lambda r: ("f", struct.unpack("<f", r.read(WORLD + 0x80, 4))[0]),
    "?GetDistanceToImpact@CPawn@@QEBAMXZ": lambda r: ("f", struct.unpack("<f", r.read(WORLD + 0x84, 4))[0]),
    "?GetValue@CCurveObj@@QEBAMM@Z": lambda r: ("f", 10.0 + r.f32(1)),
    "?GetBodyPartPos@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z": out_vector(0x90),
    "?SetLocalAngles@CEntity@@QEAAXAEBV?$ndAngle3@M@@@Z":
        lambda r: r.m.calls.append(("SetLocalAngles", r.arg(0), r.read(r.arg(1), 12))),
    "?BlendToFOV_DEPRECATED@CPawnSkills@@QEAAXAEAVCPawnFOV@@0MMMM@Z": blend("BlendToFOV", 3, 4),
    "?BlendAndRestoreFOV_DEPRECATED@CPawnSkills@@QEAAXAEAVCPawnFOV@@0MM@Z": blend("RestoreFOV", 3, 2),
    AIR: recorded("IsInAir", 9, 8), MONITOR: lambda r: 0x7700, INFO: world_qword(10)}
IMPORTS = look.IMPORTS | {
    "asinf": lambda r: ("f", math.asin(max(-1.0, min(1.0, r.f32(0))))), "atan2f": lambda r: ("f", math.atan2(r.f32(0), r.f32(1)))}


def scene(w, angles=(0.1, 0.0, 0.3), terminal=1, phys=1, vehicle=0xFFFFFFFF, platform=(0, 0, 0, 1), pov=0.0, cctrl=1, air=0,
          ground=5.0, impact=50.0, camera=1, camera_kind=6, fov_on=0, limits=((-1.4, 0, 0), (1.4, 0, 0)), yaw_limits=0,
          sway=((0, 0, 0), (0, 0, 0)), shake=((0, 0, 0), (0, 0, 0)), weapon=0, iron=0, falling=0.0, idle=0.0, curve=0,
          look_down=(1.0, 0.5, -60.0, 5.0, 40.0), snap=(9.0, 0.5, 0.0), previous=(0.1, 0.2, 0.3), target=1, binding=None,
          recoil=0.07):
    """A CPawnBeautifierFirst with all it reads. `look_down`: idle and falling time needed, angle, speed, acceleration."""
    data = bytearray(0x800)
    data[0x1E0 + 0x17D] = iron
    data[0x400 + 0x8C:0x400 + 0x98] = floats(*angles)
    entity = bytearray(0x80)
    struct.pack_into("<Q", entity, 8, 0x51)
    entity[0x20:0x60] = floats(1, 0, 0, 3, 0, 1, 0, 4, 0, 0, 1, 5, 0, 0, 0, 1)
    if binding:
        struct.pack_into("<Q", entity, 0x70, w.alloc(bytes(0xE9) + bytes([binding[0], 0, 0]) + struct.pack("<I", binding[1])))
    pawn = bytearray(0xD0)
    struct.pack_into("<Q", pawn, 8, w.alloc(struct.pack("<QI4xQ", 0x52, 3, w.alloc(bytes(entity)))))
    struct.pack_into("<Q", pawn, 0x70, w.alloc(bytes(data)))

    controller = w.alloc(struct.pack("<Q", w.alloc(bytes(0x268) + struct.pack("<Q", AIR))))
    character = bytearray(0x590)
    struct.pack_into("<Q", character, 0x370, controller if cctrl else 0)
    character[0x570:0x580] = floats(*platform)
    names = w.alloc(struct.pack("<QQ16I", 0, 16, *range(100, 116)))
    kind = w.alloc(struct.pack("<QQ16I", 0, camera_kind, *range(100, 105), 105 if camera == 1 else 7, *range(106, 116)))
    cam = bytearray(0x160)
    struct.pack_into("<Q", cam, 0, w.alloc(struct.pack("<QQ", 0, INFO)))
    cam[0x14C:0x150] = floats(1.25)
    terminal_object = w.alloc(struct.pack("<Q", w.alloc(bytes(0x28) + struct.pack("<Q", MONITOR))))
    w.write(WORLD, struct.pack(
        "<11Q", terminal_object if terminal else 0, weapon and 0x4000, 0x4100, w.alloc(bytes(character)) if phys else 0, names,
        vehicle, w.alloc(bytes(cam)) if camera else 0, w.alloc(bytes(0x124) + floats(pov) + bytes(0x80)),
        w.alloc(bytes(0xC4) + floats(*sway[1])), air, kind))
    w.write(WORLD + 0x80, floats(ground, impact) + bytes(8) + floats(1.5, -2.0, 0.5))
    w.u64(w.va("?ms_instance@CTerminalManager@@1PEAV1@EA"), 0x9000)

    d = bytearray(0x250)
    struct.pack_into("<Q", d, 0x18, w.alloc(bytes(pawn)))
    d[0x28:0x34] = floats(*sway[0])
    d[0x34:0x40] = floats(0.5, 0.6, recoil)
    d[0xB8:0xD0] = floats(*limits[0], *limits[1])
    d[0xD0] = yaw_limits
    d[0xEC:0x128] = floats(*shake[0], *shake[1], falling, idle, -20.0, -70.0, 10.0, 5.0, 15.0, 0.4, 0.6)
    d[0x128] = fov_on
    d[0x138:0x14C] = floats(snap[0], snap[1], *previous)
    struct.pack_into("<Q", d, 0x150, w.alloc(struct.pack("<QI4xQ", 7, 5, w.alloc(bytes(entity)) if target else 0)))
    d[0x158:0x17C] = floats(3.0, 1.0, -0.5, snap[2], *look_down)
    struct.pack_into("<QQ", d, 0x180, curve and 77, 0 if curve == 2 else w.alloc(struct.pack("<Q", 0 if curve == 3 else 0x8800)))
    return w.alloc(bytes(d))


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS,
                  "fakes": {k: v for k, v in FAKES.items() if k != name}})


FALL = dict(air=1, falling=1.0, idle=2.0)
OPTIONS = [dict(), dict(terminal=0), dict(phys=0), dict(phys=0, fov_on=1), dict(vehicle=3), dict(vehicle=3, platform=(0, 0, 0.1, 0.99)),
           dict(platform=(0, 0, 0.1, 0.99)), dict(vehicle=3, platform=(0, 0.7071, 0, 0.7071)), dict(pov=1e-6), dict(pov=2e-6),
           dict(pov=-7.0), dict(cctrl=0, fov_on=1), dict(air=1), dict(fov_on=1, falling=3.0), FALL, FALL | dict(ground=1.0),
           FALL | dict(ground=0.5, fov_on=1), FALL | dict(idle=0.0), FALL | dict(idle=0.0, pov=1.0), FALL | dict(falling=0.4), FALL | dict(falling=0.6),
           FALL | dict(falling=0.0), FALL | dict(impact=9.0, fov_on=1), FALL | dict(impact=10.0),
           FALL | dict(look_down=(1.0, 0.5, -60.0, 100.0, 40.0)), FALL | dict(look_down=(1.0, 0.5, 60.0, 5.0, 40.0)),
           FALL | dict(look_down=(1.0, 0.5, 60.0, 5.0, 4e4))] + [
    FALL | dict(angles=(math.radians(a), 0.0, 0.3), **o) for a in (-20.0, -45.0, -59.99, -61.0, -70.0, -75.0, 10.0)
    for o in (dict(), dict(camera=0), dict(camera=2), dict(camera_kind=5, fov_on=1), dict(curve=1), dict(curve=2), dict(curve=3))] + [
    dict(angles=(a, 0.1, 3.0)) for a in (1.4, 1.5, -1.4, -1.5, 9.0)] + [
    dict(angles=(0.1, 0.1, yaw), yaw_limits=1, limits=((-1.4, 0, lo), (1.4, 0, hi)))
    for yaw in (-3.0, -1.0, 0.0, 0.5, 1.0, 2.0, 3.0, 7.0) for lo, hi in ((-0.5, 0.5), (0.5, 1.0), (1.0, 0.5), (-1.0, -0.5), (6.5, 7.5))] + [
    dict(sway=((0.01, 0.02, 0.03), (0.05, 0.06, 0.07)), shake=((0.1, 0.2, 0.3), (0.4, 0.5, 0.6)), weapon=g, iron=i)
    for g in (0, 1) for i in (0, 1)] + [
    dict(binding=b) for b in ((1, 1), (0, 1), (1, 0), (1, 2))] + [
    dict(snap=s, target=t) for s in ((0.1, 0.5, 0.0), (0.1, 0.5, 0.1), (0.1, 0.5, 0.2), (0.5, 0.5, 0.0), (-0.1, 0.5, -1.0)) for t in (0, 1)]
case(f"?ComputeLookAngles{SELF}MEAA?AV?$ndAngle3@M@@M@Z", "ptr", [
    (lambda w, o=o, dt=dt: [scene(w, **o), bytes(12), ("f", dt)]) for o in OPTIONS for dt in (0.0166, 0.001)] + [
    (lambda w: [scene(w, **FALL), bytes(12), ("f", 1.5)])] + [
    (lambda w, a=[rng.uniform(-3, 3) for _ in range(9)]: [
        scene(w, angles=(a[0] / 3, a[1], a[2]), sway=(a[3:6], a[6:9])), bytes(12), ("f", 0.01)]) for _ in range(60)])
case(f"?UpdateSnapAtTarget{SELF}IEAAXMAEAV?$ndAngle3@M@@@Z", "void", [
    (lambda w, s=s, p=p, t=t: [scene(w, snap=s, previous=p, target=t), ("f", 0.02), floats(1.0, 2.0, 3.0)])
    for s in ((0.1, 0.5, 0.0), (0.25, 0.5, 0.25), (0.1, 0.5, 0.2), (0.5, 0.5, 0.0), (-0.1, 0.5, -1.0), (0.499, 0.5, 0.0))
    for p in ((0.1, 0.2, 0.3), (-3.0, 3.0, 3.1), (3.0, -3.1, -3.1), (-9.0, 9.0, 0.0)) for t in (0, 1)])
case(f"?SnapAtTarget{SELF}QEAAXMAEBV?$TEntityHandle@VCEntity@@@@AEBV?$ndVec_tpl@M$02@@M@Z", "void", [
    (lambda w: [scene(w), ("f", 0.3), struct.pack("<Q", w.alloc(struct.pack("<QI4xQ", 8, 2, 0))), floats(1, 2, 3), ("f", 0.1)])])
case(f"?RestoreFOV{SELF}IEAAXXZ", "void", [
    (lambda w, o=o: [scene(w, fov_on=1, **o)]) for o in (dict(), dict(terminal=0), dict(camera=0), dict(camera=2),
                                                        dict(camera_kind=5), dict(camera_kind=16))])
