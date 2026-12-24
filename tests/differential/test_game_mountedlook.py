"""code/game/weapons/mountedweaponinputlistener.cpp, code/game/camera/camerathirdcomponent.cpp: other views the mouse turns"""
import random
import struct

import test_game_aim as aim
import test_game_beautifier_look as look
from test_game_look import WORLD, recorded, world_qword

rng = random.Random(9)
LOOK_MW, MORTAR = 0xA64F4C06, 0x4F26202E
DRIVER = 0x5FF180


def angles(r):
    r.write(r.arg(1), r.read(WORLD + 0xC0, 12))
    return r.arg(1)


def signal(r):
    r.m.calls.append(("Signal", r.arg(0), r.arg(1) & 0xFFFFFFFF if r.arg(1) >> 32 else r.read(r.arg(1), 4)))


FAKES = {k: aim.FAKES[k] for k in ("?GetIronsightFOV@CWeapon@@QEBAAEAVCPawnFOV@@XZ", "?GetInstance@CGamerProfileManager@@SAPEAV1@XZ")} | {
    "?GetUser@CMountedWeapon@@QEAAPEAVCPawn@@XZ": recorded("GetUser", 16, 8),
    "?GetWeapon@CMountedWeapon@@QEAAPEAVCWeapon@@XZ": world_qword(17),
    "?IsGamePadActive@CProfileSpecificGameConfig@@QEBA_NXZ": recorded("IsGamePadActive", 18, 8),
    "?GetAngles@CEntity@@QEBA?AV?$ndAngle3@M@@XZ": angles,
    "?GetValue@CCurveObj@@QEBAMM@Z": lambda r: ("f", 0.5 + 3 * r.f32(1)),
    "?Signal@CGOStateMachineDriver@@QEAAXVCStringID@@@Z": signal,
    DRIVER: world_qword(19)}


def scene(w, values=(0.0, 0.0), stick=(0.3, 0.4), user=1, weapon=1, pad=0, percent=0.0, helper=0, turned=(0.0, 0.0, 0.5),
          angles=(0.1, 0.0, 0.3), curves=(0, 0), invert=(0, 0, 0, 0), profile=1, frame=0.0166):
    listener = aim.scene(w, percent=percent, frame=frame, angles=angles)
    me = w.m.u64(listener + 0x188)
    skills = w.m.u64(me + 0x70) + 0x1E0
    w.write(skills + 0x80, bytes([helper]))
    w.u64(me, w.alloc(bytes(0x100) + struct.pack("<Q", DRIVER)))
    config = bytearray(0x100)
    struct.pack_into("<3f", config, 0x74, 1.1, 1.2, 1.3)
    struct.pack_into("<I4xf2I", config, 0x88, invert[0], 0.85, *invert[1:3])
    manager = w.m.u64(WORLD + 8 * 13)
    if profile:
        w.u64(w.m.u64(manager + 0x40) + 0xB8, w.alloc(bytes(config)))
    gun = w.alloc(struct.pack("<QQ", 0, w.alloc(struct.pack("<QI4xQ", 1, 2, 0x6600))) + bytes(0x20)) if weapon else 0
    w.write(WORLD + 0x80, struct.pack("<4Q", me if user else 0, gun, pad, 0x7100))
    w.write(WORLD + 0xC0, struct.pack("<3f", *turned))
    properties = bytearray(0x440)
    for at, on in ((0x408, curves[0]), (0x420, curves[1])):
        struct.pack_into("<QQ", properties, at, on and 5, 0 if on == 2 else w.alloc(struct.pack("<Q", 0 if on == 3 else 0x8800)))
    mounted = w.alloc(bytes(0x20) + struct.pack("<Q", w.alloc(bytes(properties))))
    return w.alloc(bytes(0x18) + struct.pack("<Q6f", mounted, 9.0, 9.0, *values, *stick))


def action(signal, axes, mouse=0, used=2):
    return struct.pack("<I6fI2iB3x", signal, *axes, 0.0, 0.0, 0.0, 0.0, used, -1, -1, mouse)


def statics(w):
    w.u32(0x182D2A4A0, 3)
    w.u32(0x182D2A49C, 0x91BEED6E)
    w.u32(0x182D2A498, 0xA566C5BE)


def execute(act, active=1, **o):
    def setup(w):
        statics(w)
        return [scene(w, **o), act, struct.pack("<QB7x", 0, active)]
    return setup


AXES = [(0.0, 0.0), (0.2, -0.3), (-0.0022, 0.0022), (1.0, 1.0)]
EXECUTE = [dict(), dict(active=0), dict(user=0), dict(helper=1), dict(curves=(1, 0)), dict(curves=(0, 1)), dict(curves=(1, 1)),
           dict(curves=(2, 3)), dict(invert=(1, 0, 0)), dict(invert=(0, 1, 0)), dict(invert=(0, 0, 1))]
CASES = [{"name": "?Execute@CMountedWeaponInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
          "ret": "void", "fakes": FAKES, "imports": look.IMPORTS, "inputs": [
              execute(action(LOOK_MW, a, m), **o) for a in AXES for m in (0, 1) for o in EXECUTE] + [
              execute(action(LOOK_MW, AXES[1], 1, used=n)) for n in (0, 1, 3)] + [
              execute(action(MORTAR, (v, 0.0), used=n), user=u) for v in (0.0, 0.4, 0.5, 0.6, -1.0) for n in (0, 1) for u in (0, 1)] + [
              execute(action(77, AXES[1]))]}]
UPDATE = [dict(), dict(user=0), dict(weapon=0), dict(pad=1), dict(percent=0.4), dict(percent=0.4, pad=1), dict(helper=1),
          dict(turned=(0.2, 0.1, -3.0)), dict(frame=0.0), dict(angles=(1.5, 0.0, -3.1))]
CASES.append({"name": "?UpdateTerminalListener@CMountedWeaponInputListener@@UEAAXAEAUSContext@ITerminalInputListener@@_N@Z",
              "ret": "void", "fakes": FAKES, "imports": look.IMPORTS, "inputs": [
                  (lambda w, o=o, b=b: [scene(w, values=(0.2, -0.1), **o), 0, b]) for o in UPDATE for b in (0, 1)] + [
                  (lambda w, v=[rng.uniform(-1, 1) for _ in range(8)]: [
                      scene(w, values=v[:2], turned=v[2:5], angles=v[5:8]), 0, 0]) for _ in range(40)]})


def third(act, distance=3.0, flags=(0, 0, 0)):
    camera = bytes(0xE8) + struct.pack("<5f3B5x", distance, 9.0, 9.0, 1.0, 2.0, *flags)
    return lambda w: [w.alloc(bytes(0x18) + struct.pack("<Q", w.alloc(camera))), act, 0]


w_timer = "?ms_instance@CTimer@@1PEAV1@EA"


def with_timer(inner):
    def setup(w):
        w.u64(w.va(w_timer), w.alloc(bytes(0xB0)))
        return inner(w)
    return setup


CASES.append({"name": "?Execute@CCameraThirdInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
              "ret": "void", "inputs": [with_timer(third(action(s, a, m, used=n), d, f)) for a, d in (
                  ((0.5, -0.25), 3.0), ((-25.0, 0.3), 1.0), ((-19.0, 7.0), 2.0)) for m in (0, 1) for n in (0, 1, 2)
                  for f in ((0, 0, 0), (1, 0, 0)) for s in (0x0BB091AE, 0x2B3AD402, 0x0FF29F13, 0x9FD71256, 0x3DC52EEC, 0xF01041DC, 1)]})
