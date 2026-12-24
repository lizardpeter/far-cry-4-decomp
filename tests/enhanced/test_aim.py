"""P0010, P0011, P0012: how far a mouse count turns the view"""
import math
import os
import random
import struct
from pathlib import Path

import test_engine_inputcontroller as controller
import test_game_aim as aim
import test_game_look as look
import test_game_mountedlook as mounted
from harness import MASK, XMM, World, X
from tables import read_tsv

ROOT = Path(__file__).resolve().parents[2]

LISTENER = "@CPawnInputListener@@"
FIRST = "@CPawnBeautifierFirst@@"
CONTEXT = "AEAUSContext@ITerminalInputListener@@"
STAND_IN = {0x5FF1C0: controller.execute, 0x5FF1D0: lambda r: 0x7700}
FRAME_COUNTER = 8  # in CTimer
SLOTS = 0x5FFC00  # terminal, sway, listener, the type of components that the pawn doesn't have


def slot(i):
    return lambda r: r.m.u64(SLOTS + 8 * i)


FAKES = {k: v for k, v in (controller.FAKES | aim.FAKES).items() if k not in (
    "?GetFrameGameTime@CTimer@@QEBAMXZ", controller.EXECUTE, look.SLOW, f"?UpdateLook{LISTENER}AEAAXM@Z",
    f"?ApplyAimingHelpers{LISTENER}AEAAXPEAVCWeapon@@MAEAM1_N@Z")} | {
    look.SLOW: look.FAKES[look.SLOW], 0x5FF1C0: controller.execute,
    "?GetTerminalFocusedOnEntity@CTerminalManager@@QEAAPEAVCTerminal@@VEntityId@@@Z": slot(0),
    "?GetProceduralSway@CPawn@@QEAAAEAVCProceduralSway@@XZ": slot(1),
    "?GetInputListener@CPawn@@QEAAAEAVCPawnInputListener@@XZ": slot(2),
    "?GetClassHierarchyInfo@CCharacterPhysComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": slot(3),
    "?GetClassHierarchyInfo@CPawnEnemyMonitor@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": slot(3),
    "?GetGameRules@CGameModeManager@@QEBAPEAVCGameRules@@XZ": slot(0),
    "??$Query@VCGRQueryIsCoopGame@@@CGameRules@@QEAA_NPEAVCGRQueryIsCoopGame@@@Z": lambda r: 0,
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z":
        lambda r: 0 if r.m.read(r.arg(1), 4) == b"none" else r.m.u64(look.WORLD + 24)}
IMPORTS = controller.IMPORTS | look.IMPORTS
UNIT = 0.0066


def quick_return():
    """Machine._return without spoiling the volatile registers, which is most of a stand-in's cost over so many frames"""
    def _return(mu, result):
        if isinstance(result, tuple):
            mu.reg_write(XMM[0], struct.unpack("<I", struct.pack("<f", result[1]))[0])
        mu.reg_write(X.UC_X86_REG_RAX, 0 if isinstance(result, tuple) or result is None else result & MASK)
    return _return


def replaced(m):
    """The functions of the look's own patches."""
    REPLACED.update(r["name"] for r in read_tsv(ROOT / "build/pc_proto/enhanced/redirects.tsv")
                    if r["patch"] in ("P0006", "P0010", "P0011", "P0012", "P0115", "P0116"))


def forget_translations(m):
    """The emulator keeps translated what was at the start of the replaced functions before."""
    for name in REPLACED:
        m.mu.ctl_remove_cache(m.vas[name][0], m.vas[name][0] + 16)


def done(m):
    m.reset()
    forget_translations(m)
    m.__dict__.pop("_return", None)


class Game:
    """The path of a count, from the input controller to the pawn's angles, frame after frame. Everything on it is the
    original's or the enhanced build's code, which call each other as in the game; around it are stand-ins."""

    def __init__(self, m, enhanced=True, sensitivity=1.5, ads=1.0, angles=(0.0, 0.0, 0.0), acceleration=None, menu=0.85,
                 invert=0, stick=(0.0, 0.0), sway=0.0, limit=100.0, **options):
        replaced(m)
        self.m, self.time, self.yaw, self.pitch, self.sway = m, 0.0, 0.0, 0.0, sway
        m.reset()
        m._return = quick_return()
        w = self.w = World(m)
        if enhanced:  # as the loader does, but with a jump the harness can write anywhere
            for name in REPLACED:  # not m.write, which would write the replacement's own start as well
                at = m.vas[name][0]
                m.journal.append((at, m.read(at, 5)))
                m.mu.mem_write(at, b"\xE9" + struct.pack("<i", m.recon.exports[name] - at - 5))
            m.write(m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], struct.pack("<2f", sensitivity, ads))
        forget_translations(m)
        self.listener = aim.scene(w, angles=angles, attached=0, **options)
        w.write(self.listener + 0xE4, b"\x01")
        self.pawn = m.u64(self.listener + 0x188)
        self.data = m.u64(self.pawn + 0x70)
        self.effective = self.data + 0x600 + 0x8C
        w.write(self.data + 0x400 + 0x8C, struct.pack("<3f", *angles))  # what it wants, before the first look
        self.timer = m.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"))
        config = m.u64(self.listener + 0x190)
        w.write(config + 0x90, struct.pack("<f", menu))
        w.write(config + 0x88, struct.pack("<I", invert))
        w.u64(w.m.u64(m.u64(look.WORLD + 8 * 13) + 0x40) + 0xB8, config)

        self.controller, _, _ = controller.scene(
            [controller.binding(controller.PAIR_ALWAYS, 2, 3, dead=(0.2, 0.95, 0.1)),
             controller.binding(controller.PAIR, 0, 1, kind=controller.MOUSE, sensitivity=0.0002, curve=(0.72, 0.28))],
            values=(0, 0, *stick), accel=acceleration)(w)
        w.u64(m.u64(self.controller + 0x48), w.alloc(struct.pack("<QQ", 0, 0x5FF1C0)))
        w.write(m.u64(self.controller + 0x1B8) + 0x10, struct.pack("<I", 0x2B3AD402))  # the signal is `look`
        self.context = w.alloc(struct.pack("<QB7x", 0, 1))
        self.action, self.result = w.alloc(bytes(0x30)), w.alloc(bytes(16))
        self.sway_block = w.alloc(bytes(0x100))
        w.write(SLOTS, struct.pack(
            "<4Q", 0x7600, self.sway_block, self.listener, w.alloc(struct.pack("<QQ", 0, 5) + b"none" * 5)))
        d = bytearray(0x250)
        struct.pack_into("<Q", d, 0x18, self.pawn)
        struct.pack_into("<6f", d, 0xB8, -limit, 0, 0, limit, 0, 0)
        struct.pack_into("<Q", d, 0x150, w.alloc(struct.pack("<QI4xQ", 7, 5, 0)))
        self.beautifier = w.alloc(bytes(d))
        # the entity has no binding, so its angles aren't set
        proxy = m.u64(self.pawn + 8)
        w.u64(proxy + 0x10, w.alloc(bytes(0x80)))
        self.last = self.angles()

    def angles(self):
        return struct.unpack("<3f", self.m.read(self.effective, 12))

    def run(self, name, *args):
        self.m.call(self.m.vas[name][0], args, "void")

    def frame(self, x, y, dt=0.01, paused=0):
        m, w = self.m, self.w
        m.calls = []
        w.write(self.timer + 0x48, struct.pack("<d", dt))
        w.write(self.timer + 0x58, bytes([paused]))
        w.write(controller.WORLD, struct.pack("<f", x))
        w.write(controller.WORLD + 8, struct.pack("<f", y))
        self.run("?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z", self.controller, 0, 1)
        for c in m.calls:
            if c[0] == "Execute":
                w.write(self.action, c[1])
                self.run(f"?Execute{LISTENER}UEAAXAEBVCActionValue@@{CONTEXT}@Z", self.listener, self.action, self.context)
        self.run(f"?UpdateTerminalListener{LISTENER}UEAAX{CONTEXT}_N@Z", self.listener, self.context, 0)
        if self.sway:
            self.time += dt
            w.write(self.sway_block + 0xC4, struct.pack("<3f", self.sway * math.sin(7 * self.time), 0, self.sway * math.cos(5 * self.time)))
        self.run(f"?ComputeLookAngles{FIRST}MEAA?AV?$ndAngle3@M@@M@Z", self.beautifier, self.result, ("f", dt))
        now = self.angles()
        self.pitch += math.degrees(now[0] - self.last[0])
        self.yaw += math.degrees(math.remainder(now[2] - self.last[2], 2 * math.pi))
        self.last = now


REPLACED = set()


def close(got, wanted, within, what):
    assert abs(got - wanted) <= within, f"{what}: {got:.6f} degrees instead of {wanted:.6f}"


COUNTS = 36364  # a full turn at sensitivity 1.5, which is 28.9 cm at 3200 counts an inch


# One and seven counts a frame take many frames, so they make a tenth of a turn, unless FC4_FULL_TURN is set (minutes).
PART = 1 if os.environ.get("FC4_FULL_TURN") else 10


def split(kind, rng, counts):
    left = counts
    while left:
        n = min(left, kind if isinstance(kind, int) else rng.choice((1, 2, 3, 9, 30, 41, 250, 900, 4000)))
        left -= n
        yield n


def full_turn(call):
    m = call.machine
    rng = random.Random(1)
    replaced(m)
    assert f"?ProcessLook{LISTENER}AEAAXAEBVCInputAxisValue@@{CONTEXT}@Z" in REPLACED
    ads = dict(iron=1, percent=1.0)
    for kind, options, factor in (
            (1, dict(), 1.0), (7, dict(), 1.0), (100, dict(), 1.0), (1000, dict(), 1.0), ("random", dict(), 1.0),
            (7, ads, 1.0), (100, ads, 1.0), (1000, ads, 1.0), ("random", ads, 1.0),
            ("random", ads | dict(ads=0.5), 0.5), (100, dict(ads=0.5), 1.0)):
        g = Game(m, angles=(0.1, 0.0, 0.3), acceleration=1.6, **options)
        part = PART if kind in (1, 7) else 1
        for n in split(kind, rng, COUNTS // part):
            g.frame(n, 0, rng.choice((0.0004, 0.001, 0.002, 0.0069, 0.0166, 0.05)))
        close(g.yaw, -(COUNTS // part) * 1.5 * UNIT * factor, 0.0005, f"{kind} counts a frame, {options}")
        close(g.pitch, 0.0, 1e-6, "pitch")

    # nothing about the pawn matters, nor the settings of the menu
    for options in (dict(sprint=1), dict(sprint=1, sprint_locked=1), dict(cover=1), dict(cover=1, iron=1), dict(menu=4.0), dict(menu=0.2),
                    dict(percent=0.5), dict(weapon=0), dict(used=1, answer=1), dict(intuition=0.5, slowmo=0.3), dict(slowmo=0.3),
                    dict(network=1, percent=0.6), dict(weapon=0, gadget=1), dict(follow=1), dict(sway=0.02),
                    dict(drives=1), dict(drives=1, desired=1), dict(can_flick=(1, 1), marksman=1, iron=1)):
        g = Game(m, **options)
        total = 0
        for i in range(60):
            x, y = rng.randrange(-50, 50), rng.randrange(-20, 20)
            total += x
            g.frame(x, y, rng.choice((0.001, 0.01)))
        wobble = math.degrees(options.get("sway", 0)) * 2
        close(g.yaw, -total * 1.5 * UNIT, 1e-4 + wobble, f"{options}")

    # tiny turns aren't lost: a thousandth of the sensitivity, 0.00001 degrees a count, less than a float's step near pi
    g = Game(m, sensitivity=0.01, ads=0.15, angles=(0.0, 0.0, 3.0), **ads)
    for _ in range(3000):
        g.frame(1, 0, 0.001)
    close(g.yaw, -3000 * 0.01 * 0.15 * UNIT, 2e-5, "tiny turns")

    # pitch, both ways and inverted; its limit still holds and leaves nothing behind
    for invert, sign in ((0, 1), (1, -1)):
        g = Game(m, invert=invert)
        for y in (5, -3, 40, 1, 1, 1, -90):
            g.frame(0, y)
        close(g.pitch, sign * -45 * 1.5 * UNIT, 2e-5, f"pitch, invert {invert}")
    g = Game(m, limit=0.5)
    g.frame(0, 100000)
    g.frame(0, -100)
    close(g.pitch, math.degrees(0.5) - 100 * 1.5 * UNIT, 2e-5, "after the pitch limit")

    # recoil is taken back first, and the hand's turn is the sum of both
    g = Game(m)
    recoil = m.u64(m.u64(look.WORLD + 8) + 0xA0) + 0x88
    g.w.write(recoil, struct.pack("<f", 0.01))
    g.frame(0, -20)
    left = struct.unpack("<f", m.read(recoil, 4))[0]
    close(g.pitch, 0.0, 1e-6, "pitch while there is recoil")
    close(math.degrees(0.01 - left), 20 * 1.5 * UNIT, 1e-5, "recoil taken back")
    g.frame(0, -100)
    close(g.pitch - math.degrees(0.01), -120 * 1.5 * UNIT, 2e-5, "beyond the recoil")

    # frames without time keep the counts; a paused game drops them; so does a reset; a wheel holds the view
    g = Game(m)
    for n, dt, paused in ((10, 0.0, 0), (0, 0.0, 0), (5, 0.01, 0), (0, 0.01, 0), (1000, 0.01, 1), (0, 0.01, 0)):
        g.frame(n, 0, dt, paused)
    close(g.yaw, -15 * 1.5 * UNIT, 2e-5, "frames without game time")
    g = Game(m, wheels=(1, 0, 0))
    g.frame(100, 100)
    close(g.yaw, 0.0, 0.0, "an open wheel")
    g = Game(m, flags=(1, 0, 0))
    g.frame(-100, 0)
    g.frame(100, 0)
    close(g.yaw, -100 * 1.5 * UNIT, 2e-5, "turning left is blocked")
    # a pad that drifts inside its dead zone after the mouse moved
    g = Game(m, stick=(0.15, 0.1))
    g.frame(10, 0)
    for _ in range(20):
        g.frame(0, 0)
    close(g.yaw, -10 * 1.5 * UNIT, 2e-5, "a stick at rest")
    # the same for the stick as in the original
    turned = []
    for enhanced in (False, True):
        g = Game(m, enhanced=enhanced, stick=(0.9, -0.4), sprint=1)
        for _ in range(5):
            m.write(g.listener + 0xAC, struct.pack("<ff", 1e18, 1e18))  # the original averages growing values (B0028)
            g.frame(0, 0)
        turned.append((g.yaw, g.pitch))
    assert turned[0] == turned[1] and turned[0][0] < -0.01, f"the stick turns by {turned}"
    # the original for comparison: the same counts, split differently
    ends = []
    for n in (10, 100):
        g = Game(m, enhanced=False)
        for _ in range(1000 // n):
            g.frame(n, 0)
        ends.append(g.yaw)
    assert abs(ends[0]) < 0.6 * abs(ends[1]), f"the original should turn less for slow counts: {ends}"
    done(m)


PROCESS = f"?ProcessLook{LISTENER}AEAAXAEBVCInputAxisValue@@{CONTEXT}@Z"
UPDATE = f"?UpdateLook{LISTENER}AEAAXM@Z"
RESET = f"?ResetInputs{LISTENER}AEAAXXZ"
faithful = {c["name"]: c for c in look.CASES + mounted.CASES}


def stick_only(inputs):
    """those of the differential tests' inputs that come from a stick"""
    def build(item):
        def setup(w):
            args = item(w)
            if w.m.read(args[0] + 0xE8, 1) != b"\0":
                w.write(args[0] + 0xE8, b"\0")
            w.write(args[0] + 0xAC, struct.pack("<ff", 1e18, 1e18))  # nothing to average with (test_frame_rate.py)
            w.write(args[0] + 0xE6, b"\1")  # the stick's value is this frame's (test_look_elsewhere.py)
            return args
        return setup
    return [build(i) for i in inputs[::2]]


def reset(call):
    m = call.machine
    g = Game(m)
    g.frame(50, 0, 0.0)
    fakes = dict(m.fakes)
    g.run(RESET, g.listener)
    m.fakes = fakes
    g.frame(0, 0, 0.01)
    close(g.yaw, 0.0, 0.0, "counts from before a reset")
    done(m)


def nothing_left(call):
    m = call.machine
    g = Game(m)
    g.frame(50, 0)
    before = g.yaw
    for _ in range(3):  # no action comes, as when a menu has the devices: the last movement isn't used again
        g.run(UPDATE, g.listener, ("f", 0.01))
        g.run(f"?ComputeLookAngles{FIRST}MEAA?AV?$ndAngle3@M@@M@Z", g.beautifier, g.result, ("f", 0.01))
    assert g.angles() == g.last and before != 0, f"the view turned again by the same counts: {g.angles()} after {g.last}"
    done(m)


# --- the late latch asks how the next counts will turn the view (enhanced/latch/latch_input.cpp)
TURN = "?LatchTurnPerCount@@YA_NAEAVCPawn@@AEAULatchTurn@@@Z"
GET_COMPONENT = "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z"
BEAUTIFIER_INFO = "?GetClassHierarchyInfo@CPawnBeautifierComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ"
CONTEXT_BEAUTIFIER = "??$GetContextBeautifier@VCPawnBeautifierFirst@@@CPawnBeautifierComponent@@QEAAPEAVCPawnBeautifierFirst@@XZ"


def turn_per_count(g, taking=1):
    """(yaw and pitch per count, room to the left, right, up, down) in radians, or None if the mouse has no view to turn"""
    m, out = g.m, g.w.alloc(bytes(24))
    m.call(m.recon.exports["?SetGameMotion@RawInput@@YAXAEBUGameMotion@1@@Z"], [g.w.alloc(struct.pack("<3qB7x", 0, 0, 0, taking))], "void")
    return struct.unpack("<6f", m.read(out, 24)) if m.call(m.recon.exports[TURN], [g.pawn, out], "bool") & 0xFF else None


def late_counts(call):
    """What the latch adds for counts is what the simulation turns by for the same counts one frame later."""
    m = call.machine
    beautifier, info = [0], [0]
    m.use(FAKES | {CONTEXT_BEAUTIFIER: lambda r: beautifier[0], GET_COMPONENT: lambda r: 0x7800 if r.m.read(r.arg(1), 4) == b"eyes"
                   else FAKES[GET_COMPONENT](r), BEAUTIFIER_INFO: lambda r: info[0]}, None, IMPORTS)

    def game(**options):
        g = Game(m, **options)
        beautifier[0], info[0] = g.beautifier, g.w.alloc(struct.pack("<QQ", 0, 6) + b"eyes" * 6)
        g.frame(3, 0)
        return g

    for options in ({}, dict(invert=1), dict(sensitivity=6.0), dict(ads=0.5, iron=1, percent=1.0), dict(ads=0.5, iron=1, percent=0.4),
                    dict(sway=0.0, angles=(0.3, 0.0, 3.1)), dict(menu=0.1)):
        g = game(**options)
        yaw, pitch, *room = turn_per_count(g)
        before = g.yaw, g.pitch
        g.frame(40, -25)
        for got, wanted in ((40 * yaw, g.yaw - before[0]), (25 * pitch, g.pitch - before[1])):  # the map negates y
            assert wanted and abs(math.degrees(got) - wanted) < 1e-5, f"{options}: {math.degrees(got)} degrees, not {wanted}"
        assert room[0] > 3 and room[1] > 3, f"room for the yaw: {room}"
    # up to the limits of the pitch, and no further
    g = game(limit=1.0)
    _, pitch, left, right, up, down = turn_per_count(g)
    top = g.pitch
    g.frame(0, -math.copysign(1e6, pitch))
    close(g.pitch - top, math.degrees(up), 1e-4, "to the upper limit")
    assert turn_per_count(g)[4] == 0.0, "room above the limit"
    # and where the mouse doesn't turn it
    g = game()
    assert turn_per_count(g) and not turn_per_count(g, taking=0), "a mouse that isn't the game's"
    for name, at, value in (("locked", g.listener + 0xE7, b"\x01"), ("the yaw is limited", g.beautifier + 0xD0, b"\x01"),
                            ("a later frame", g.timer + FRAME_COUNTER, struct.pack("<I", 77)),
                            ("paused", g.timer + 0x58, b"\x01"), ("a stick", None, None)):
        old = at and m.read(at, len(value))
        if at:
            g.w.write(at, value)
        else:
            g = Game(m, stick=(0.9, -0.4))
            beautifier[0] = g.beautifier
            g.frame(0, 0)
        assert not turn_per_count(g), f"the latch turns the view: {name}"
        if at:
            g.w.write(at, old)
            assert turn_per_count(g), name
    for at, sides in ((g.listener + 0xE9, 2), (g.listener + 0xEA, 3), (g.listener + 0xEB, 4)):
        g = game()
        g.w.write(g.listener + 0xE9 + sides - 2, b"\x01")
        assert turn_per_count(g)[sides] == 0.0 and turn_per_count(g)[2 if sides == 3 else 3] > 3, "a blocked side"
    beautifier[0] = 0
    assert not turn_per_count(g), "not the view of the player's eyes"
    done(m)


# --- mounted weapons and the camera behind the player
MOUNTED = f"@CMountedWeaponInputListener@@UEAAX"
M_EXECUTE, M_UPDATE = f"?Execute{MOUNTED}AEBVCActionValue@@{CONTEXT}@Z", f"?UpdateTerminalListener{MOUNTED}{CONTEXT}_N@Z"
THIRD = f"?Execute@CCameraThirdInputListener@@UEAAXAEBVCActionValue@@{CONTEXT}@Z"


def gun_turn(m, splits, dt, enhanced=True, ads=1.0, raw_y=0, **options):
    """(yaw, pitch) in degrees that `splits` counts, one item a frame, turn a mounted weapon"""
    m.reset()
    w = World(m)
    mounted.statics(w)
    m.write(m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], struct.pack("<2f", 1.5, ads))
    me = mounted.scene(w, frame=dt, angles=(0.0, 0.0, 0.0), turned=(0.0, 0.0, 0.5), **options)
    pawn = m.u64(look.WORLD + 0x80)
    desired = m.u64(pawn + 0x70) + 0x400 + 0x8C
    w.write(desired, bytes(12))
    context = w.alloc(struct.pack("<QB7x", 0, 1))
    act = w.alloc(bytes(0x30))
    start = struct.unpack("<3f", m.read(desired, 12))
    where = m.recon.exports if enhanced else {n: v[0] for n, v in m.vas.items() if n in (M_EXECUTE, M_UPDATE)}
    for x in splits:
        w.write(act, struct.pack("<I6fI2iB3x", mounted.LOOK_MW, x * 0.0022, raw_y * 0.0022, 0, x, raw_y, 0, 2, -1, -1, 1))
        m.call(where[M_EXECUTE], [me, act, context], "void")
        m.call(where[M_UPDATE], [me, context, 0], "void")
    now = struct.unpack("<3f", m.read(desired, 12))
    m.reset()
    return math.degrees(math.remainder(now[2] - start[2], 2 * math.pi)), math.degrees(math.remainder(now[0] - start[0], 2 * math.pi))


def gun(call):
    m = call.machine
    want = -1000 * 1.5 * UNIT
    for n in (1, 10, 250):
        for dt in (0.001, 0.0166) if n > 1 else (0.004,):
            for o in (dict(), dict(percent=1.0), dict(percent=0.4), dict(curves=(1, 1)), dict(pad=1)) if n == 10 else (dict(),):
                close(gun_turn(m, [n] * (1000 // n), dt, **o)[0], want, 0.0005, f"mounted, {n} counts a frame, {dt} s, {o}")
    close(gun_turn(m, [10] * 100, 0.01, ads=0.5, percent=1.0)[0], want / 2, 0.0005, "mounted, down the sights")
    for invert, sign in ((0, 1), (1, -1)):
        close(gun_turn(m, [0] * 10, 0.01, raw_y=30, invert=(invert, 0, 0, 0))[1], sign * 300 * 1.5 * UNIT, 0.001, f"mounted pitch, {invert}")
    slow, fast = (gun_turn(m, [10] * 100, dt, enhanced=False)[0] for dt in (0.0166, 0.001))
    assert abs(slow) > 10 * abs(fast), "the original should depend on the frame time"


def third(call):
    m = call.machine
    for name, x in (("look", 10), ("killcam", 400)):
        for dt in (0.001, 0.0166):
            for enhanced in (True, False):
                m.reset()
                w = World(m)
                timer = bytearray(0xB0)
                struct.pack_into("<d", timer, 0x48, dt)
                w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(timer)))
                m.write(m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], struct.pack("<2f", 1.5, 1.0))
                signal = 0x2B3AD402 if name == "look" else 0x0FF29F13
                act = struct.pack("<I6fI2iB3x", signal, x * 0.0002, -2 * x * 0.0002, 0, x, -2 * x, 0, 2, -1, -1, 1)
                args = mounted.third(act)(w)
                m.call(m.recon.exports[THIRD] if enhanced else m.vas[THIRD][0], args, "void")
                yaw, pitch = (v * dt for v in struct.unpack("<2f", m.read(m.u64(args[0] + 0x18) + 0xEC, 8)))
                if enhanced:
                    close(yaw, x * 1.5 * UNIT, 1e-5 * x, f"{name}, yaw at {dt} s")
                    close(pitch, -2 * x * 1.5 * UNIT, 1e-5 * x, f"{name}, pitch at {dt} s")
                else:
                    assert abs(yaw) < 0.1 * x * 1.5 * UNIT, "the original should turn it by next to nothing"
    m.reset()


def mouse_off(item):  # the action's mark is 0x28 into it
    def setup(w):
        args = item(w)
        args[1] = args[1][:0x28] + b"\0" + args[1][0x29:]
        return args
    return setup


CASES = [
    {"name": PROCESS, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": full_turn,
     "same": stick_only(faithful[PROCESS]["inputs"])},
    {"name": UPDATE, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": nothing_left,
     "same": stick_only(faithful[UPDATE]["inputs"])},
    {"name": UPDATE, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": late_counts},
    {"name": RESET, "ret": "void", "imports": IMPORTS, "check": reset, "fakes": FAKES | {
        "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": lambda r: 0}},
    {"name": M_EXECUTE, "ret": "void", "fakes": mounted.FAKES, "imports": mounted.look.IMPORTS, "check": gun,
     "same": [mouse_off(i) for i in faithful[M_EXECUTE]["inputs"]]},
    {"name": M_UPDATE, "ret": "void", "fakes": mounted.FAKES, "imports": mounted.look.IMPORTS, "check": gun,
     "same": faithful[M_UPDATE]["inputs"]},
    {"name": THIRD, "ret": "void", "check": third, "same": [mouse_off(i) for i in faithful[THIRD]["inputs"]]}]
