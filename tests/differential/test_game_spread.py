"""code/game/weapons/weaponfirebulletstrategy.cpp, code/game/pawn/beautifiers/spreadfactorstabiliser.cpp: how far shots go astray"""
import random
import struct

import test_game_weapon as weapon
from test_game_weapon import Scene, byte, f32, i32, pack

rng = random.Random(101)
CASES = []
S, C = "@CWeaponFireBulletStrategy@@", "@CSpreadFactorStabiliser@@"
MORE = 0x5FF6C0  # more of what the stand-ins say: IsInAir, IsFallingAndLandingEnabled, IsPerformingJump, full auto, data, body, listener


def say(i):
    def fn(r):
        r.m.calls.append((i, r.arg(0)))
        return r.m.u64(MORE + 8 * i)
    return fn


FAKES = weapon.FAKES | {
    "?IsInAir@CPawn@@QEBA_NXZ": say(0), "?IsFallingAndLandingEnabled@CPawn@@QEBA_NXZ": say(1), "?IsPerformingJump@CPawn@@QEBA_NXZ": say(2),
    "?HasBonusOfType@CBonusPlanOwner@@QEBA_NW4EBonusAttribute@@@Z": lambda r: r.m.calls.append(("HasBonus", r.arg(0), r.arg(1) & 0xFFFFFFFF)) or r.m.u64(MORE + 24),
    "?GetEffectiveData@CPawn@@QEBAAEBVCPawnDataContainer@@XZ": say(4), "?GetBody@CPawn@@QEAAAEAVCPawnBody@@XZ": say(5),
    "?GetInputListener@CPawn@@QEAAAEAVCPawnInputListener@@XZ": say(6),
    "?GetDistanceToGround@CPawn@@QEBAMXZ": lambda r: ("f", 1.75),
    "?StopBurstSounds@CWeaponFireBulletStrategy@@IEAAXPEAVCPawn@@@Z": lambda r: r.m.calls.append(("StopBurstSounds", r.arg(0), r.arg(1))),
}
SPREADS = (2.0, 3.75, 1.7, 3.5, 0.2, 1.0, 0.25, 0.9, 4.0, 4.5)  # standing, crouched, both down the sights, jumping: an AK47's, about


class Shooter(Scene):
    def __init__(self, w, air=(0, 0, 0), full_auto=0, stance=0, speed=(0, 0, 0), walking=(4.0, 1.0), look=0.0, override=0.0, burst=(0, 0),
                 clamp=0, modifiers=(1.4, 0.0, 6.0, 3.0), blind=1.25, base=2.0, factor=(0.0, 0.0), parts=(), multiplier=1.0, spreads=SPREADS,
                 fitted=(), **how):
        super().__init__(w, **how)
        data = w.alloc(bytes(0x200))
        w.u32(data + 0x128, stance)
        w.write(data + 0x148, pack(*speed))
        body = w.alloc(bytes(0x100))
        w.write(body + 0x7C, pack(walking[1], walking[0]))
        listener = w.alloc(bytes(0x200))
        w.f32(listener + 0x108, look)
        w.f32(self.skills + 0x180, override)
        w.write(MORE, struct.pack("<7Q", *air, full_auto, data, body, listener))
        p = self.bullet_props = w.alloc(bytes(0x600))
        w.write(p + 0x380, struct.pack("<iB", *burst))
        w.write(p + 0x39C, pack(10.0, 60.0, 0.2, 0.2))
        w.u8(p + 0x3AC, clamp)
        w.write(p + 0x3B0, pack(*spreads, *modifiers))
        w.f32(p + 0x3EC, blind)
        w.f32(p + 0x4E8, 0.2)
        s = self.bullet = w.alloc(bytes(0x800))
        w.u64(s + 0x60, self.weapon)
        w.u64(s + 0xC0, p)
        w.write(s + 0x640, pack(*factor))
        w.f32(s + 0x698, multiplier)
        for i in range(4):  # movement, turn, jump, base spread
            left, time, now, saved, was = parts[i] if i < len(parts) else (0.0, 0.2, 0.0, 0, 0.0)
            w.write(s + 0x648 + 0x14 * i, pack(now, left, time) + bytes([saved, 0, 0, 0]) + pack(was))
        w.f32(self.impl + 0x26C, base)
        if fitted:
            handles = b""
            for there, on, values in fitted:
                c = w.alloc(bytes(0x98) + pack(*values) + bytes([on, 0, 0, 0]))
                e = w.alloc(bytes(0x78) + struct.pack("<Q", c if there else 0))
                handles += bytes(0x10) + struct.pack("<Q", w.alloc(struct.pack("<QI4xQ", 5, 3, e))) + bytes(0xE8)
            w.write(self.impl + 0x428, struct.pack("<QI", w.alloc(handles), len(fitted)))


def case(name, ret, args, hows):
    CASES.append({"name": name, "ret": ret, "fakes": FAKES, "inputs": [lambda w, h=h: args(Shooter(w, **h)) for h in hows]})


# --- the stabiliser
def stabiliser(*state):
    now, left, time, saved, was = state
    return pack(now, left, time) + bytes([saved, 0, 0, 0]) + pack(was)


STATES = [(1.5, left, 0.2, saved, was) for left in (-0.1, 0.0, 0.01, 0.1, 0.2) for saved in (0, 1) for was in (0.0, 3.0)]
CASES += [
    {"name": "??0CSpreadFactorStabiliser@@QEAA@M@Z", "ret": "ptr", "inputs": [[b"\x55" * 20, ("f", 0.7)], [b"\x55" * 20, ("f", 1.0)]]},
    {"name": "?SetSpreadFactor" + C + "QEAAXM@Z", "ret": "void", "inputs": [[stabiliser(*s), ("f", 0.75)] for s in STATES[::3]]},
    {"name": "?Update" + C + "QEAAXM@Z", "ret": "void", "inputs": [[stabiliser(*s), ("f", d)] for s in STATES[::2] for d in (0.0, 0.01, 0.05, 0.3)]},
    {"name": "?ResetStabilisationCounter" + C + "QEAAXM@Z", "ret": "void", "inputs": [[stabiliser(*s), ("f", t)] for s in STATES[::5] for t in (-1.0, 0.0, 0.3)]},
    {"name": "?UpdateStabilisationInfluence" + C + "QEAAXXZ", "ret": "void", "inputs": [[stabiliser(*s)] for s in STATES]},
]

# --- the strategy
JUMP = dict(air=(1, 1, 1))
AIM = [dict(ads=a, percent=p, stance=c) for a in (0, 1) for p in (0.0, 0.3, 0.7499, 0.75, 0.9, 1.0) for c in (0, 1, 2)]
case("?GetBurstLength" + S + "UEBAHXZ", "u32", lambda s: [s.bullet], [dict(burst=(3, 1)), {}])
case("?FiresInBursts" + S + "UEBA_NXZ", "bool", lambda s: [s.bullet], [dict(burst=(n, b), full_auto=a) for n in (-1, 0, 1, 3) for b in (0, 1) for a in (0, 1)])
case("?NotifyTriggerReleased" + S + "UEAAXPEAVCPawn@@@Z", "void", lambda s: [s.bullet, s.pawn], [dict(mode=m) for m in (0, 1, 2)])
case("?GetActualSpreadData" + S + "QEAAPEBVCSpreadData@@PEAVCPawn@@AEAM@Z", "ptr", lambda s: [s.bullet, s.pawn, pack(9.0)],
     AIM + [JUMP | a for a in AIM[::5]] + [dict(air=a, percent=0.5) for a in ((1, 0, 1), (1, 1, 0), (0, 1, 1))])

NAME = "?UpdateBulletSpread" + S + "IEAAXPEAVCPawn@@@Z"
HOW = [dict(a) for a in AIM] + [
    dict(speed=(1.0, 2.0, 0.5)), dict(speed=(9.0, 2.0, 0.5)), dict(speed=(9.0, 2.0, 0.5), ads=1), dict(speed=(4.0, 0, 0)),
    dict(look=-0.5, modifiers=(1.4, 0.7, 6.0, 3.0)), dict(override=2.0, look=0.5, modifiers=(1.4, 0.7, 6.0, 3.0)), JUMP, dict(air=(1, 0, 0)),
    dict(air=(1, 1, 0)), dict(air=(1, 1, 1), ads=1, percent=1.0), dict(IsBehindCover=1), dict(IsBehindCover=1, ads=1, percent=0.8),
    dict(base=2.00005), dict(base=1.9999), dict(base=1.99), dict(base=2.1, parts=[(0, .2, 0, 0, 0)] * 3 + [(0.1, 0.2, 0.3, 1, 0.6)]),
    dict(base=2.0, parts=[(0.1, .2, 0.4, 0, 0)] * 3 + [(0.1, 0.2, 0.3, 1, 0.6)]), dict(factor=(1.75, 1.2)), dict(factor=(1.75, 1.2), clamp=1),
    dict(factor=(9.0, 9.0), clamp=1), dict(clamp=1, multiplier=-1.0), dict(multiplier=0.0), dict(multiplier=0.5),
    dict(fitted=[(1, 1, (0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 2.0))]), dict(fitted=[(1, 1, (0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 2.0))], ads=1, percent=1.0),
    dict(fitted=[(0, 1, (9,) * 7), (1, 0, (9,) * 7), (1, 1, (1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.0))], ads=1, percent=0.8, speed=(1, 1, 1), look=0.25,
         modifiers=(1.4, 0.7, 6.0, 3.0))]
for _ in range(120):
    r = lambda a, b: struct.unpack("<f", pack(rng.uniform(a, b)))[0]  # noqa: E731
    HOW.append(dict(ads=rng.randint(0, 1), percent=rng.choice((0.0, r(0, 1), 1.0)), stance=rng.randint(0, 2), speed=(r(-4, 4), r(-4, 4), r(-1, 1)),
                    walking=(r(3, 6), r(0.5, 1.2)), look=rng.choice((0.0, r(-1, 1))), modifiers=tuple(r(0, 3) for _ in range(4)),
                    air=tuple(rng.randint(0, 1) for _ in range(3)), IsBehindCover=rng.randint(0, 1), base=r(0, 4), factor=(r(0, 2), r(0, 2)),
                    parts=[(r(-0.1, 0.2), 0.2, r(0, 1), rng.randint(0, 1), r(0, 1)) for _ in range(4)], multiplier=rng.choice((1.0, r(0.5, 2))),
                    clamp=rng.randint(0, 1), spreads=tuple(r(0, 5) for _ in range(10)),
                    fitted=[(1, rng.randint(0, 1), tuple(r(0.5, 1.5) for _ in range(7))) for _ in range(rng.randint(0, 3))]))
case(NAME, "void", lambda s: [s.bullet, s.pawn], HOW)
