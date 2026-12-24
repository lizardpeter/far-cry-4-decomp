"""code/game/weapons/weaponfirebulletsetupshot.cpp, CWeaponFireBulletStrategy::UseImpl, code/game/pawn/pawnbody.cpp: a shot, up to its direction"""
import math
import random
import struct

import test_game_spread as spread
import test_game_weapon as weapon
from test_game_look import WORLD  # noqa: F401
from test_game_weapon import address, pack

rng = random.Random(103)
SHOT = "@CWeaponFireBulletSetupShot@@"
VEC, QUAT = "AEAV?$ndVec_tpl@M$02@@", "AEAV?$Quaternion4@M@Gear@@"
AT = 0x5FF5C0  # more answers: graphic component, reticle, active, bone found, rays a frame, multiplier, owner's part, parent, binding, networked strategy
f32 = lambda x: struct.unpack("<f", pack(x))[0]  # noqa: E731


def say(i, name=None):
    def fn(r):
        if name:
            r.m.calls.append((name, r.arg(0), r.arg(1) if name in ("GetBody",) else 0))
        return r.m.u64(AT + 8 * i)
    return fn


def component(r):
    tag = r.read(r.arg(1), 4)
    return r.m.u64(AT) if tag == b"GRAF" else weapon.component(r)


def give(name, *values, out=1, extra=()):
    def fn(r):
        r.m.calls.append((name, *(r.arg(i) & 0xFFFFFFFF for i in extra)))
        r.write(r.arg(out), pack(*values))
        return r.arg(out)
    return fn


def bone(r):
    r.m.calls.append(("bone", r.arg(0), r.read(r.arg(1), 4)))
    if r.m.u64(AT + 24):
        r.write(r.arg(2), pack(0.05, 0.6, 1.55))
    return r.m.u64(AT + 24)


def reticle(r):
    r.m.calls.append(("reticle", r.arg(0)))
    r.write(r.arg(1), pack(10.1, 21.0, 31.7))
    return 1


def randoms(r):
    r.m.calls.append(("random", r.f32(0), r.f32(1)))
    return "f", 0.3 * r.f32(0) + 0.7 * r.f32(1)


def quadrant(r):  # the result, the strategy, the pawn, the quadrant and the first one
    r.m.calls.append(("quadrant", r.arg(0), r.arg(2), r.arg(3), r.arg(4) & 0xFFFFFFFF, r.arg(5) & 0xFFFFFFFF))
    r.write(r.arg(1), pack(0.01, 0.002, -0.02))
    return r.arg(1)


def fill(r):
    r.m.calls.append(("fill", r.arg(0), r.arg(1)))
    r.write(r.arg(0), b"\x33" * (r.arg(1) - r.arg(0)))


def shoot(r):
    r.m.calls.append(("ShootBullet", r.arg(0), r.arg(1), r.arg(2) & 0xFFFFFFFF, r.arg(3), r.read(r.arg(3) + 0x2C, 4)))


def parent(r):
    proxy = r.m.u64(AT + 56)
    r.write(proxy + 8, struct.pack("<I", r.i32(0) * 0 + struct.unpack("<i", r.read(proxy + 8, 4))[0] + 1))
    r.write(r.arg(1), struct.pack("<Q", proxy))
    return r.arg(1)


def used(r):
    r.m.calls.append(("OnEvent", r.arg(0), r.m.canon(r.m.u64(r.arg(1))), r.read(r.arg(1) + 0xC, 9), r.read(r.arg(1) + 0x16, 2), r.read(r.arg(1) + 0x18, 8)))


FAKES = spread.FAKES | {
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": component,
    "?GetClassHierarchyInfo@CGraphicComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": lambda r: r.m.u64(AT + 80),
    "?GetWorldPos@CBulletImpact@@QEBA?AV?$ndVec_tpl@M$02@@XZ": give("GetWorldPos", 14.0, 60.0, 29.0),
    "?GetReticleAttachment@CWeapon@@QEBAPEAVCWeaponAttachmentComponent@@XZ": say(1),
    "?IsReticleActive@CWeaponAttachmentComponent@@QEBA_NXZ": say(2),
    "?GetReticleWorldPosition@CWeaponAttachmentComponent@@QEBA_NAEAV?$ndVec_tpl@M$02@@@Z": reticle,
    "?GetWeaponOrAttachementBoneLocalPos@SWeaponImpl@CWeapon@@QEBA_NAEBVCStringID@@PEAV?$ndVec_tpl@M$02@@@Z": bone,
    "?GetBindingOffsetTransform@CBindingComponent@@QEAAXAEAU?$Matrix44_tpl@M@@@Z": give(
        "GetBindingOffsetTransform", 0.8, 0.6, 0, 0, -0.6, 0.8, 0, 0, 0, 0, 1, 0, 0.01, 0.02, 0.03, 1),
    "?GetBodyPartModelPos@CPawnBody@@QEBAXW4BodyPart@1@" + VEC + "@Z": give("GetBodyPartModelPos", 0.02, 0.1, 1.6, out=2, extra=(1,)),
    "?GetBodyPartModelRot@CPawnBody@@QEBAXW4BodyPart@1@" + QUAT + "@Z": give("GetBodyPartModelRot", 0.1, 0.0, 0.0, 0.995, out=2, extra=(1,)),
    "?ndRandFloat@@YAMXZ": lambda r: ("f", 0.4), "?ndRandRange@@YAMMM@Z": randoms,
    "?ComputeRandomShootDirFromQuadrant@CWeaponFireBulletSetupShot@@AEAA?AV?$ndAngle3@M@@PEAVCWeaponFireBulletStrategy@@PEAVCPawn@@II@Z": quadrant,
    "??$CopyConstructRangeWith@USDelayedBullet@CWeaponFireBulletStrategy@@PEAU12@@@YAXPEAUSDelayedBullet@CWeaponFireBulletStrategy@@0AEBU01@@Z": fill,
    "?ShootBullet@CWeaponFireBulletStrategy@@IEAAXPEAVCPawn@@KAEAUSDelayedBullet@1@@Z": shoot,
    "?RegisterStatistic@CWeaponFireStrategy@@IEAAXPEAVCPawn@@W4ID@Statistic@@K@Z":
        lambda r: r.m.calls.append(("RegisterStatistic", r.arg(0), r.arg(1), r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFFFFFFFF)),
    "?WithdrawClipAmmo@SWeaponImpl@CWeapon@@QEAAHH@Z": lambda r: r.m.calls.append(("WithdrawClipAmmo", r.arg(0), r.arg(1) & 0xFFFFFFFF)),
    "?GetOwner@CEquipmentBase@@QEBAPEAVCPawn@@XZ": say(6), "?IsBound@CEntity@@QEBA_NXZ": lambda r: r.m.u64(AT + 64),
    "?GetParent@CBindingComponent@@QEBA?AV?$TEntityHandle@VCEntity@@@@XZ": parent,
    address(3, 0): lambda r: r.m.calls.append(("GetProperties", r.arg(0))) or r.m.u64(AT + 88),
    address(3, 8): lambda r: r.m.calls.append(("rays", r.arg(0))) or r.m.u64(AT + 32),
    address(3, 16): lambda r: ("f", 0.75), address(3, 24): lambda r: r.m.calls.append(("networked", r.arg(0))) or r.m.u64(AT + 72),
    address(3, 32): used}
IMPORTS = {"powf": lambda r: ("f", f32(math.pow(r.f32(0), r.f32(1)))), "asinf": lambda r: ("f", f32(math.asin(r.f32(0)))),
           "atan2f": lambda r: ("f", f32(math.atan2(r.f32(0), r.f32(1))))}


def quat(pitch, roll, yaw):
    cx, sx, cy, sy, cz, sz = (g(a / 2) for a in (pitch, roll, yaw) for g in (math.cos, math.sin))
    return cz * cy * sx - sz * sy * cx, cz * sy * cx + sz * cy * sx, sz * cy * cx - cz * sy * sx, sy * sx * sz + cy * cx * cz


class Shot(spread.Shooter):
    def __init__(self, w, graphic=1, reticle=0, active=1, on_bone=0, rays=20, owner=None, bound=0, parented=1, given=0, seed=0, camera=(0.1, 0.0, 0.7),
                 offset=(0.01, 0.02, -0.03), offset_pos=(0.1, 0.2, -0.05), aim=None, bone_name=0xFFFFFFFF, quadrants=0, power=1.5, now=0.5, flags=1,
                 pellets=1, queued=0, infinite=0, random=0x1234567, asks=1, numbers=(1.0, 1.0, 1.0, 1.0), scatter=(2.0, 3.0, 1.0, 1.5), shots=0, **how):
        super().__init__(w, **how)
        m = w.m
        entity = m.u64(m.u64(self.weapon + 8) + 0x10)
        body, data = m.u64(spread.MORE + 40), m.u64(spread.MORE + 32)
        for e, at in ((entity, (3.0, 4.0, 5.0)), (self.pawn_entity, (10.0, 20.0, 30.0))):
            c, s = math.cos(0.4), math.sin(0.4)
            w.write(e + 0x20, pack(c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, *at, 1))
        w.u64(entity + 0x70, w.alloc(bytes(0x100)) if bound != 2 else 0)
        body = w.alloc(bytes(0x200))
        w.u64(spread.MORE + 40, body)
        w.write(body + 0x1B0, pack(*quat(*camera), 10.05, 20.1, 31.6))
        w.write(data + 0x80, pack(*offset))
        w.write(data + 0xAC, pack(*offset_pos))
        w.write(data + 0x1B0, pack(0.004, 0.0, -0.006))
        p, s = self.bullet_props, self.bullet
        w.write(p + 0x378, struct.pack("<B3xi", quadrants, pellets))
        w.write(p + 0x388, pack(*scatter, power))
        vtable = bytearray(0x1D0)
        struct.pack_into("<Q", vtable, 0x1C0, address(3, 0))
        struct.pack_into("<Q", vtable, 0x1B0, address(3, 24))
        w.u64(s, w.alloc(bytes(vtable)))
        w.write(s + 0x44, pack(0.1, 0.2, 1.7) + struct.pack("<iB", seed, given))
        w.u32(s + 0xE8, random)
        w.u32(s + 0x3C4, shots)
        w.u8(s + 0x69C, flags)
        w.write(s + 0x6C0, w.vector([b"\x22" * 0x40] * queued, 8) if queued else bytes(16))
        w.write(self.impl + 0x32C, pack(*(aim or (0, 0, 0))))
        w.u8(self.impl + 0x344, aim is not None)
        w.f32(self.impl + 0x264, now)
        w.u32(self.props + 0x1134, bone_name)
        w.u32(self.props + 0x1F4, 2)
        w.u8(self.props + 0x11A8, infinite)
        service = w.alloc(struct.pack("<Q", w.alloc(bytes(0x378) + struct.pack("<Q", address(3, 8)) + bytes(0xC0) + struct.pack("<Q", address(3, 16)))))
        w.u64(w.va("?ms_currentGameModeInstance@CWeaponsService@@0PEAV1@EA"), service)
        w.u64(w.va("?ms_currentGameModeInstance@CPlayerParamsService@@0PEAV1@EA"), service)
        listening = w.alloc(struct.pack("<Q", w.alloc(bytes(0x58) + struct.pack("<Q", address(3, 32)))) + bytes(0x80))
        w.write(AT, struct.pack("<12Q", 0x7500 if graphic else 0, w.alloc(bytes(0x100)) if reticle else 0, active, on_bone, rays, 0,
                                self.pawn if owner is None else owner, w.alloc(struct.pack("<QI4xQ", 9, 3, listening if parented else 0)), bound, asks,
                                w.alloc(struct.pack("<QQ", 0, 32) + b"GRAF" * 16), p))


def setup(quadrant=0, **how):
    def build(w):
        s = Shot(w, **how)
        return [struct.pack("<i", 2), s.bullet, s.pawn, bytes(12), bytes(12), quadrant]
    return build


IRON = dict(ads=1, percent=1.0)
WAYS = [dict(), dict(aim=(0.1, 0.0, 0.2)), IRON, IRON | dict(aim=(0.1, 0.0, 0.2)), IRON | dict(reticle=1), IRON | dict(reticle=1, active=0),
        IRON | dict(bone_name=0x123), IRON | dict(bone_name=0x123, on_bone=1), IRON | dict(bone_name=0x123, on_bone=1, reticle=1)]
INPUTS = [setup(**a) for a in WAYS] + [setup(graphic=0), setup(given=1), setup(quadrants=1), setup(quadrant=3, quadrants=1), setup(now=0.0),
                                       setup(offset=(0, 0, 0), offset_pos=(0, 0, 0))]
for _ in range(80):
    r = lambda a: rng.uniform(-a, a)  # noqa: E731
    INPUTS.append(setup(**rng.choice(WAYS) | dict(camera=(r(1.4), r(0.2), r(3.1)), offset=(r(0.1), r(0.1), r(0.1)), offset_pos=(r(0.2), r(0.2), r(0.2)),
                                                  now=rng.uniform(0, 5), power=rng.uniform(0.5, 3))))
SPREAD = [lambda w, q=q, on=on, how=how: [struct.pack("<i", 2), (s := Shot(w, **how)).bullet, s.pawn, pack(0.2, 0.0, 1.0), q, on]
          for q in (0, 1, 5) for on in (0, 1) for how in (dict(), dict(scatter=(5.0, 1.0, 1.0, 1.0)), *(dict(random=99991 * n) for n in range(6)))]
# strategy flags and ammunition; bursts; the spread's part; pellets; the event
USE = [dict(a) for a in spread.AIM] + [
    dict(flags=0), dict(infinite=1), dict(networked=1), dict(networked=1, asks=0, IsFocusedOn=0), dict(networked=1, IsFocusedOn=0),
    dict(networked=1, IsFocusedOn=0, IsHosting=1), dict(networked=1, IsFocusedOn=0, IsHosting=1, IsAI=1), dict(owner=0), dict(IsAI=1), dict(IsBehindCover=1),
    dict(burst=(3, 1)), dict(burst=(3, 1), shots=1), dict(burst=(3, 1), shots=2), dict(burst=(3, 1), shots=2, full_auto=1), dict(mode=0), dict(mode=2),
    dict(modifiers=(1, 0, 0, 0.0)), dict(factor=(0.4, 0.3)), dict(factor=(3.0, 0.3)), dict(factor=(-3.0, 0.3)), dict(percent=0.5), dict(percent=0.5, stance=1),
    dict(ads=1, percent=0.75), dict(ads=1, percent=0.7), dict(ads=1, percent=1.0, stance=1),
    dict(fitted=[(1, 1, (0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 2.0))]), dict(fitted=[(1, 1, (0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 2.0))], ads=1, percent=1.0),
    dict(fitted=[(0, 1, (9,) * 7), (1, 0, (9,) * 7), (1, 1, (1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.5)), (1, 1, (1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.0))]),
    dict(given=1), dict(given=1, seed=77), dict(seed=77), dict(pellets=8), dict(pellets=8, rays=5), dict(pellets=3, queued=2), dict(pellets=3, queued=4, rays=3),
    dict(pellets=0), dict(bound=1), dict(bound=1, parented=0), dict(bound=2)] + [dict(impl=[(0x108, struct.pack("<i", n))]) for n in (1, 2, 5)]

CASES = [
    {"name": "?SetupShot1st" + SHOT + "QEAAXPEAVCWeaponFireBulletStrategy@@PEAVCPawn@@" + VEC + "2I@Z", "ret": "void", "inputs": INPUTS, "fakes": FAKES,
     "imports": IMPORTS},
    {"name": "?ApplyRandomAngleSpread" + SHOT + "AEAAXPEAVCWeaponFireBulletStrategy@@PEAVCPawn@@AEAV?$ndAngle3@M@@I_N@Z", "ret": "void",
     "inputs": SPREAD, "fakes": FAKES, "imports": IMPORTS},
    {"name": "?UseImpl@CWeaponFireBulletStrategy@@IEAAXPEAVCPawn@@@Z", "ret": "void", "fakes": FAKES,
     "inputs": [lambda w, h=h: [(s := Shot(w, **h)).bullet, s.pawn] for h in USE]},
    {"name": "?GetCachedCameraPartPos@CPawnBody@@QEBA?AV?$ndVec_tpl@M$02@@XZ", "ret": "ptr", "inputs": [[bytes(range(256)) * 2, bytes(16)]]},
    {"name": "?GetCachedCameraPartRot@CPawnBody@@QEBA?AV?$Quaternion4@M@Gear@@XZ", "ret": "ptr", "inputs": [[bytes(range(256)) * 2, bytes(16)]]}]
