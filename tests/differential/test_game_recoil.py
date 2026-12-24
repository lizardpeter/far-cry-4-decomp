"""code/game/pawn/beautifiers/pawnbeautifier.cpp, code/engineservices/gameobjectstatemachine/gostate.cpp: recoil over time, and the state that times shots"""
import random
import struct

import test_game_weapon as weapon
from test_game_weapon import Scene, pack

rng = random.Random(102)
MORE = 0x5FF6C0  # first person, the weapon in the hands, data wanted and effective, the next curve's kind


def value(r):  # a curve for each handle: past 0 and 1 at its ends, so that the limits show
    kind = r.m.u64(r.arg(0))
    r.m.calls.append(("GetValue", kind, r.f32(1)))
    return "f", r.f32(1) * 1.3 - 0.1 if kind & 1 else 1.1 - 1.2 * r.f32(1)


say = lambda i: lambda r: r.m.u64(MORE + 8 * i)  # noqa: E731
FAKES = {k: v for k, v in weapon.FAKES.items()} | {
    "?IsFirstPerson@CPawn@@QEBA_NXZ": say(0), "?GetEquippedWeapon@CInventoryViewPawn@@QEBAPEAVCWeapon@@XZ": say(1),
    "?GetDesiredData@CPawn@@QEAAAEAVCPawnDataContainer@@XZ": say(2), "?GetEffectiveData@CPawn@@QEBAAEBVCPawnDataContainer@@XZ": say(3),
    "?GetValue@CCurveObj@@QEBAMM@Z": value,
    "?Update@CProceduralRecoil@@QEAAXMPEAVCPawn@@@Z": lambda r: r.m.calls.append(("ProceduralRecoil", r.arg(0), r.f32(1), r.arg(2)))}


def recoil(desired, shot, state, timers, dt, curves=15, first=1, armed=1, times=(0.2, 0.2, 0.3), **how):
    """`desired`: deflection, noise left and right, time to reach it, rolls, offset and its limit. `state`: the angles now and before."""
    def build(w):
        s = Scene(w, **how)
        w.write(MORE, struct.pack("<4Q", first, s.weapon if armed else 0, w.alloc(bytes(0x200)), w.alloc(bytes(0x200))))
        w.write(s.impl + 0x88, pack(*desired[:4]) + bytes([shot, 0, 0, 0]) + pack(*desired[4:]) + bytes(4) + struct.pack("<QQ", 77, 88))
        w.write(s.props + 0xE4, pack(times[1], times[2]))
        w.f32(s.props + 0x1B0, times[0])
        w.f32(s.props + 0x384, 0.8)
        for i in range(4):
            on = curves >> i & 1
            pointer = w.alloc(struct.pack("<Q", w.alloc(struct.pack("<Q", i))))
            w.write(s.props + 0x170 + 0x10 * i, struct.pack("<QQ", on or curves & 32, pointer if on or not curves & 32 else 0))
        b = w.alloc(bytes(0x100))
        w.u64(b + 0x18, s.pawn)
        w.write(b + 0x34, pack(*state, *timers))
        return [b, ("f", dt)]
    return build


SHOT = (0.03, 0.02, 0.02, 0.12, -0.04, -0.04, -0.005, 0.05)
NOW = (0.01, 0.002, -0.01, 0.02, 0.003, -0.02, 0.004, 0.006)
IDLE, UP, BACK = (0.0, 0.12, 0, 0, 0, 0, 0), (0.05, 0.12, 0, 0, 0, 0, 0.1), (0.0, 0.12, 0.1, 0.2, 0.3, 0.2, 0.0)
INPUTS = [recoil(SHOT, shot, NOW, t, dt, curves=c, ads=a, percent=p)
          for shot in (0, 1) for t in (IDLE, UP, BACK) for dt in (0.002, 0.0333, 0.05, 0.4) for c, a, p in ((15, 0, 0.0), (15, 1, 1.0), (0, 0, 0.0), (32, 0, 0.5))]
INPUTS += [recoil(SHOT, 0, NOW, UP, 0.01, first=0), recoil(SHOT, 0, NOW, UP, 0.01, armed=0), recoil((*SHOT[:3], 0.0, *SHOT[4:]), 1, NOW, IDLE, 0.01),
           recoil(SHOT, 1, NOW, IDLE, 0.12), recoil((3.1, 3.1, 3.1, *SHOT[3:]), 0, (-3.1, 0, -3.1, -3.1, 0, -3.1, 0, 0), UP, 0.01),
           recoil((-3.1, -3.1, -3.1, *SHOT[3:]), 0, (3.1, 0, 3.1, 3.1, 0, 3.1, 0, 0), UP, 0.01), recoil(SHOT, 0, (3.2, 0, -3.2, 3.2, 0, -3.2, 1, 1), BACK, 0.01),
           recoil(SHOT, 0, (0, 0, 0, 0, 0, 0, 0, 0.9), BACK, 0.01, ads=1), recoil(SHOT, 0, (0, 0, 0, 0, 0, 0, 0, -0.9), BACK, 0.01, percent=0.1),
           recoil(SHOT, 1, NOW, IDLE, 0.01, times=(0.0, 0.0, 0.0)), recoil(SHOT, 0, NOW, UP, 0.06, times=(0.0, 0.0, 0.0))]
for _ in range(150):
    r = lambda a, b: struct.unpack("<f", pack(rng.uniform(a, b)))[0]  # noqa: E731
    timers = [r(0, 0.2), r(0.1, 0.3), r(0, 0.2), r(0, 0.3), r(0.1, 0.3), r(0.1, 0.2), r(0, 0.2)]
    for i in (0, 2, 3, 6):
        timers[i] = rng.choice((0.0, timers[i]))
    INPUTS.append(recoil([r(-0.2, 0.8), r(-0.1, 0.1), r(-0.1, 0.1), r(0.05, 0.3), r(-0.1, 0.1), r(-0.1, 0.1), r(-0.05, 0.05), r(0, 0.05)], rng.randint(0, 1),
                         [r(-0.5, 0.5) for _ in range(8)], timers, r(0.001, 0.1), curves=rng.choice((15, 15, rng.randrange(16))),
                         ads=rng.randint(0, 1), percent=rng.choice((0.0, 0.5, 1.0))))


def state(percent, loop, duration, looping, paused, dt):
    return lambda w: [w.alloc(bytes(0x38) + pack(9, 8, percent) + struct.pack("<i", loop) + bytes(0x30) + pack(duration) + bytes([1, 2, 3, 4, looping, paused])),
                      0, ("f", dt)]


CASES = [
    {"name": "?UpdateRecoil@CPawnBeautifier@@IEAAXM@Z", "ret": "void", "inputs": INPUTS, "fakes": FAKES},
    {"name": "?Update@CGOState@@UEAAXPEAVIGOStateContext@@M@Z", "ret": "void", "inputs": [
        state(p, n, d, k, z, dt) for p in (0.0, 0.5, 0.99, 1.5) for n in (0, 1, 7, -3) for d in (0.0, -1.0, 0.1, 0.0769) for k in (0, 1) for z in (0, 1)
        for dt in (0.0, 0.002, 0.0333, 0.05, 0.25)]}]
