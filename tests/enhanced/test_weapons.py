"""P0100, P0101: a held trigger gives the same shots at 30 to 500 frames a second."""
import struct

import test_game_spread as spread
from session import Session
from test_game_weapon import address, pack

FPS = (30, 60, 144, 240, 500)
UPDATE, REPAIR = "?Update@CWeaponFireBulletStrategy@@UEAAXM@Z", "?Update@CWeaponFireRepairStrategy@@UEAAXM@Z"
AGE, CURRENT = 0x250, 0x264  # in the weapon: the time since the last shot, the spread of the next one
nothing = lambda r: None  # noqa: E731
component = lambda r: r.m.u64(spread.weapon.ANSWERS["Pawn"])  # noqa: E731  who asks for the wielder once more doesn't matter
f32 = lambda x: struct.unpack("<f", pack(x))[0]  # noqa: E731

# --- P0100
FAKES = spread.FAKES | dict.fromkeys((
    "?Update@CEquipmentUseStrategy@@UEAAXM@Z", "?UpdateMuzzleFx@CWeaponFireBulletStrategy@@IEAAXXZ",
    "?UpdateRecoilIKBurst@CWeaponFireBulletStrategy@@IEAAXM@Z", "?UpdateBulletChain@CWeaponFireBulletStrategy@@AEAAXXZ",
    "?UpdateValues@CFireBulletSoundEmitter@@QEAAXAEBV?$ndVec_tpl@M$02@@M@Z"), nothing) | {
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": component,
    "?GetBonus2@CBonusPlanOwner@@IEBAMPEAV1@W4EBonusAttribute@@M_N@Z": lambda r: ("f", r.f32(3))}


def shooter(w, age=1.0, held=1, speeds=(10.0, 60.0), **how):
    s = spread.Shooter(w, wielded=held, base=0.2 if how.get("ads") else 2.0, **how)
    w.u64(w.m.u64(s.weapon + 8) + 0x10, 0)  # its entity, for the sounds
    w.f32(s.impl + AGE, age)
    w.write(s.bullet_props + 0x39C, pack(*speeds))
    return s


def state(dt, age, factor, **how):
    return lambda w: [shooter(w, age=age, factor=factor, **how).bullet, ("f", dt)]


def burst(call, fps, original, interval=0.1, seconds=1.5, ads=1, speeds=(10.0, 60.0)):
    """The trigger held for a while: the spread that each shot gets, over the one without shots."""
    got = []
    with Session(call) as s:
        gun = shooter(s.w, ads=ads, percent=float(ads), speeds=speeds)
        most, shots = (0.8 if ads else 1.75), 0
        for frame in range(round(seconds * fps)):
            if frame / fps >= shots * interval - 1e-6:  # the state machine keeps what a frame runs over (docs/weapons.md)
                got.append(s.f32(gun.bullet + 0x644))
                desired = s.f32(gun.bullet + 0x640)
                s.w.f32(gun.bullet + 0x640, min(most, desired + min((shots + 1) / 3, 1) * most))  # as CWeaponFireBulletStrategy::UseImpl
                s.w.f32(gun.impl + AGE, 0.0)
                shots += 1
            s.w.f32(gun.impl + AGE, s.f32(gun.impl + AGE) + f32(1 / fps))
            s.run(UPDATE, [gun.bullet, ("f", f32(1 / fps))], original=original)
    return got


def same_spread(call):
    for how in (dict(), dict(ads=0), dict(interval=0.2), dict(ads=0, speeds=(2.0, 60.0), interval=0.2), dict(ads=0, speeds=(10.0, 30.0))):
        console = burst(call, 30, True, **how)
        assert burst(call, 30, False, **how) == console, f"{how}: 30 fps should stay as it is, bit for bit"
        for fps in FPS[1:]:
            ours = burst(call, fps, False, **how)
            apart = max(abs(a - b) for a, b in zip(ours, console, strict=True))
            assert apart < 0.045, f"{how} at {fps} fps: {apart} degrees from 30 fps"  # a frame of 144 fps isn't a part of one of 30
    for fps in (60, 240):  # those are
        apart = max(abs(a - b) for a, b in zip(burst(call, fps, False), burst(call, 30, True), strict=True))
        assert apart < 0.0005, f"{fps} fps: {apart}"
    assert burst(call, 30, True)[-1] > 0.1 and burst(call, 500, True)[-1] < 0.01, "the original should narrow too soon"
    with Session(call) as s:  # a frame that both reaches the peak and leaves it behind
        gun = shooter(s.w, age=0.05, factor=(0.5, 0.0))
        s.run(UPDATE, [gun.bullet, ("f", 0.05)])
        assert abs(s.f32(gun.bullet + 0x644) - (0.5 - 10 * (0.05 - 1 / 30))) < 1e-5 and s.f32(gun.bullet + 0x640) == 0
        assert abs(s.f32(gun.impl + CURRENT) - 2.0 - s.f32(gun.bullet + 0x644)) < 1e-5, "the shot's spread should show it at once"
        gun = shooter(s.w, age=0.02, factor=(0.5, 0.5))
        s.run(UPDATE, [gun.bullet, ("f", 0.01)])
        assert s.f32(gun.bullet + 0x640, 2) == (0.5, 0.5), "it should still be at its peak"


# --- P0101
def shoot(r):
    r.m.calls.append(("Shoot", r.arg(0), r.arg(1)))


def fill(r):
    r.write(r.arg(2), pack(1.0, 2.0, 3.0))


TOOL = FAKES | dict.fromkeys(("?UpdateFX@CWeaponFireRepairStrategy@@AEAAXHV?$ndVec_tpl@M$02@@0VndSurfaceIdx@@@Z",
                             "?UpdateFlameBoneFX@CWeaponFireRepairStrategy@@AEAAXXZ"), nothing) | {
    "?Shoot@CWeaponFireRepairStrategy@@AEAAXPEAVCPawn@@@Z": shoot,
    "?GetBodyPartPos@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z": fill,
    "?GetBodyPartDirection@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z": fill,
    "?IsFirstPerson@CPawn@@QEBA_NXZ": lambda r: 1,
    "?GetAimedAtEnitityReliabilityFactor@CWeaponFireRepairStrategy@@AEAAMXZ": lambda r: ("f", 0.5)}


class Tool(spread.Shooter):
    def __init__(self, w, ready=1, used=1, repair=0.0, stim=0.0, held=1):
        super().__init__(w, wielded=held)
        entity = w.alloc(bytes(0x40))  # what is repaired: none
        handle = w.alloc(struct.pack("<QI4xQ", 0x51, 3, 0))
        manager = w.alloc(struct.pack("<Q", w.alloc(bytes(0x118) + struct.pack("<Q", address(0, 0)))))
        w.write(address(0, 0), b"\x31\xC0\xC3")
        t = self.tool = w.alloc(bytes(0x200))
        w.u64(t + 0x60, self.weapon)
        w.write(t + 0xD0, bytes([ready, used, 0, 0]) + pack(repair, 0.5) + bytes([1, 1]))
        w.f32(t + 0xCC, 0.5)
        w.u64(t + 0xE8, handle)
        w.write(t + 0x148, pack(-1.0, 0, 0, 0, 0.3, 0, 2.0))
        w.write(t + 0x170, pack(0.0, 1.0, stim, 0.25))  # no stims are sent, only counted down for
        w.u64(t + 0x190, manager)


def tool(dt, **how):
    return lambda w: [Tool(w, **how).tool, ("f", dt)]


def repairs(call, fps, original, seconds=4):
    times, stims = [], 0
    with Session(call) as s:
        t = Tool(s.w)
        for frame in range(seconds * fps):
            before = s.f32(t.tool + 0x178)
            s.run(REPAIR, [t.tool, ("f", f32(1 / fps))], original=original)
            stims += s.f32(t.tool + 0x178) > before
            times += [frame / fps] * sum(c[0] == "Shoot" for c in s.m.calls)
    return times, stims


def ten_a_second(call):
    wanted, stims = repairs(call, 30, True)
    assert 40 <= len(wanted) <= 41
    for fps in (*FPS, 100, 165, 360):
        times, more = repairs(call, fps, False)
        assert abs(len(times) - len(wanted)) <= 1 and abs(more - 16) <= 1, f"{fps} fps: {len(times)} repairs, {more} stims"
        assert all(abs(t - i / 10) < 1.01 / fps + 1e-6 for i, t in enumerate(times)), f"{fps} fps: {times}"
    assert repairs(call, 30, False)[0] == wanted, "30 fps should stay as it is"
    assert len(repairs(call, 60, True)[0]) < 36, "the original should lose time"
    with Session(call) as s:  # a long frame isn't made up for
        t = Tool(s.w, repair=0.05, stim=0.05)
        s.run(REPAIR, [t.tool, ("f", 0.4)])
        assert s.f32(t.tool + 0xD4) == 0 and s.f32(t.tool + 0x178) == 0 and sum(c[0] == "Shoot" for c in s.m.calls) == 1


CASES = [
    {"name": UPDATE, "ret": "void", "fakes": FAKES, "check": same_spread, "same": [
        state(dt, age, factor, **how) for dt in (1 / 30, 0.004) for how in (dict(), dict(ads=1, percent=1.0), dict(held=0))
        for age, factor in ((1.5, (0.5, 0.5)), (2.0, (1.0, 0.2)), (0.1, (0.0, 0.0)), (0.1, (0.0, 0.7)), (0.1, (0.3, 0.7)), (0.0333334, (1.75, 0.2)), (0.0333334, (3.0, 0.2)))]},
    {"name": REPAIR, "ret": "void", "fakes": TOOL, "check": ten_a_second, "same": [
        tool(dt, **how) for dt in (1 / 30, 0.004) for how in (
            dict(), dict(repair=0.05, stim=0.2), dict(ready=0, repair=0.001, stim=0.001), dict(used=0, repair=0.001, stim=0.001),
            dict(held=0, repair=0.001, stim=0.001))]}]
