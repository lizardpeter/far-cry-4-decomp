"""P0102: a shot goes where the mouse had turned the view by the moment of the press. P0103: a press waits for the weapon. P0161: a shot takes its time, not whole frames.
P0160: a burst is timed from the press to the release."""
import math
import random
import struct

import test_aim as view
import test_game_shot as shot
import test_game_weapon as weapon
from harness import World
from test_raw_input import moved

PRESS = "?NoteTriggerPress@@YAXXZ"
SETUP = shot.CASES[0]["name"]
PROJECTILE = "?FindShootPosAndDir1st@CWeaponFireProjectileStrategy@@IEAAXPEAVCPawn@@AEAV?$ndVec_tpl@M$02@@1@Z"
LEFT, RIGHT, X1 = 1, 4, 0x40  # a report's bits for a button that goes down; twice that: up
CLOCK = 10_000_000  # the performance counter's
EYE = (10.05, 20.1, 31.6)
answers = {}


def hierarchy(tag):
    return lambda r: answers[tag]


def component(r):
    return {b"eyes": 0x7800, b"GRAF": 0x7500}.get(r.m.read(r.arg(1), 4), 0)


def give(key, out, before=b""):
    return lambda r: r.write(r.arg(out), before + struct.pack("<3f", *answers[key]))


FAKES = view.FAKES | {
    view.GET_COMPONENT: component, view.BEAUTIFIER_INFO: hierarchy("eyes"), view.CONTEXT_BEAUTIFIER: lambda r: answers["beautifier"],
    "?GetClassHierarchyInfo@CGraphicComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": hierarchy("GRAF"),
    "?ndRandFloat@@YAMXZ": lambda r: ("f", 0.4), "?ndRandRange@@YAMMM@Z": shot.randoms, 0x5FF1F0: lambda r: ("f", 1.0),
    "?GetBodyPartPos@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z": lambda r: r.write(r.arg(2), struct.pack("<3f", *EYE)),
    "?GetReticleAttachment@CWeapon@@QEBAPEAVCWeaponAttachmentComponent@@XZ": lambda r: 0,
    0x5FF1F4: lambda r: answers["props"],
    "?GetWorldPos@CBulletImpact@@QEBA?AV?$ndVec_tpl@M$02@@XZ": shot.give("GetWorldPos", 14.0, 60.0, 29.0),
    "?GetPos@CEntity@@QEBA?AV?$ndVec_tpl@M$02@@XZ": shot.give("GetPos", 10.0, 20.0, 30.0),
    # a projectile: along the camera, from the muzzle
    "?GetBodyPartDirection@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$ndVec_tpl@M$02@@@Z": give("dir", 2),
    "?GetNodeWorldMatrix@CGraphicComponent@@QEAA_NHAEAU?$Matrix44_tpl@M@@@Z": give("muzzle", 2, bytes(0x30)),
    "?AdjustProjectileDirectionAtPointBlank@CWeaponFireProjectileStrategy@@IEAAXPEAVCPawn@@AEAV?$ndVec_tpl@M$02@@1@Z": lambda r: None}
IMPORTS = view.IMPORTS | shot.IMPORTS | {"GetSystemMetrics": lambda r: answers.get("swap", 0) if r.arg(0) & 0xFF == 23 else 0}


def direction(pitch, yaw):  # radians
    return -math.sin(yaw) * math.cos(pitch), math.cos(yaw) * math.cos(pitch), math.sin(pitch)


def between(a, b):  # degrees
    cross = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    return math.degrees(math.atan2(math.hypot(*cross), sum(x * y for x, y in zip(a, b))))


class Player(view.Game):
    """The look's path, and in it, where the pawn's state machine shoots, the shot. The skeleton follows the view."""

    def __init__(self, m, offset=(0.0, 0.0, 0.0), spread=0.0, **options):
        m.use(FAKES, None, IMPORTS)
        answers.clear()
        super().__init__(m, **options)
        w = self.w
        for tag in ("eyes", "GRAF"):
            answers[tag] = w.alloc(struct.pack("<QQ", 0, 32) + tag.encode() * 32)
        answers["beautifier"] = self.beautifier
        params = m.u64(w.va("?ms_currentGameModeInstance@CPlayerParamsService@@0PEAV1@EA"))
        w.u64(m.u64(params) + 0x440, 0x5FF1F0)
        entity = w.alloc(bytes(0x100))
        self.impl = w.alloc(bytes(0x480))
        props = w.alloc(bytes(0x1200))
        w.u32(props + 0x1134, 0xFFFFFFFF)
        w.u64(self.impl + 0x68, props)
        w.f32(self.impl + 0x264, spread)
        self.weapon = w.alloc(struct.pack("<QQ", 0, w.alloc(struct.pack("<QI4xQ", 7, 5, entity))) + bytes(0x90) + struct.pack("<Q", self.impl))
        answers["props"] = w.alloc(bytes(0x398) + shot.pack(1.0) + bytes(0x100))
        self.strategy = w.alloc(struct.pack("<Q", w.alloc(bytes(0x1C0) + struct.pack("<Q", 0x5FF1F4))) + bytes(0x58) +
                                struct.pack("<Q", self.weapon) + bytes(0xA00))
        w.u64(self.strategy + 0x920, w.alloc(bytes(0x8F4) + b"\1" + bytes(0x100)))  # no spread
        w.write(self.effective - 0x8C + 0x80, shot.pack(*offset))
        self.offset = offset
        self.fired, self.at, self.taken, self.frames, self.trigger, self.fire = [], [0, 0], [0, 0], 0, False, None
        self.motion()

    def ours(self, name, *args):
        return self.m.call(self.m.recon.exports[name], args, "u64")

    def motion(self, taking=1):
        self.ours("?SetGameMotion@RawInput@@YAXAEBUGameMotion@1@@Z", self.w.alloc(struct.pack("<3qB7x", *self.taken, 0, taking)))

    def report(self, dx, dy, buttons=0, time=1):
        """from the mouse, as the raw input thread takes it"""
        self.ours("?Process@RawInput@@YAXPEBURAWINPUT@@I_J_N@Z", self.w.alloc(moved(dx, dy, buttons=buttons)), 1, time, 1)
        self.at = [self.at[0] + dx, self.at[1] + dy]

    def step(self, dt=0.01, press=False, fire=None, wait=0, stick=False):
        """A frame that takes the reports so far. fire: which shots, "ours" or "original"."""
        self.frames += 1
        self.w.u32(self.timer + view.FRAME_COUNTER, self.frames)
        dx, dy = self.at[0] - self.taken[0], self.at[1] - self.taken[1]
        self.taken = list(self.at)
        self.motion()
        if press:
            self.ours(PRESS)
        self.fire = fire
        self.got = []
        self.frame(0 if stick else dx, 0 if stick else -dy, dt)  # the map negates y

    def run(self, name, *args):
        if name.startswith("?ComputeLookAngles") and self.fire:
            pitch, _, yaw = self.angles()
            body = self.data + 0x10
            self.w.write(body + 0x1B0, shot.pack(*shot.quat(pitch, 0.0, yaw), *EYE))
            answers["dir"], answers["muzzle"] = direction(pitch, yaw), tuple(e + 0.8 * d for e, d in zip(EYE, direction(pitch, yaw)))
            self.pose = pitch, yaw
            for who in self.fire:
                pos, out = self.w.alloc(bytes(16)), self.w.alloc(bytes(16))
                name_, args_ = (PROJECTILE, [self.strategy, self.pawn, pos, out]) if who == "projectile" else (
                    SETUP, [self.w.alloc(bytes(16)), self.strategy, self.pawn, pos, out, 0])
                m = self.m
                m.call(m.vas[name_][0] if who == "original" else m.recon.exports[name_], args_, "void")
                self.got.append((struct.unpack("<3f", m.read(out, 12)), struct.unpack("<3f", m.read(pos, 12))))
        super().run(name, *args)


DEGREES = 1.5 * view.UNIT


def aim_at(counts, start=(0.0, 0.0), degrees=DEGREES, invert=0):
    """where the view is after these counts, right and down"""
    return direction(math.radians(start[0] + counts[1] * degrees * (1 if invert else -1)), math.radians(start[1] - counts[0] * degrees))


def turning(m, fps, speed=500.0, shots=12, later=3, seed=1, **options):
    """Presses at any time between two frames while the mouse turns the view, 1000 reports a second. How far off, in degrees,
    the shots are of the view at the press, and later shots of the same press of the view of their frame: [(original, ours)]."""
    rng, first, after = random.Random(seed), [], []
    p = Player(m, **options)
    per_report = speed / DEGREES / 1000
    report, end, frame, slope = 0, 0.0, 0, 0.31
    move = lambda n: (round(per_report * (n + 1)) - round(per_report * n), round(slope * per_report * (n + 1)) - round(slope * per_report * n))  # noqa: E731
    for n in range(shots):
        for idle in range(rng.randrange(1, 3)):  # frames without a shot
            frame += 1
            while report < frame * 1000 // fps:
                p.report(*move(report))
                report += 1
            p.step(1 / fps)
        frame += 1
        last = frame * 1000 // fps
        at = rng.randrange(report, last) if last > report else report
        clicked = None
        while report < last:
            p.report(*move(report), buttons=LEFT if report == at else 0)
            if report == at:
                clicked = tuple(p.at)
            report += 1
        if clicked is None:
            p.report(0, 0, buttons=LEFT)
            clicked = tuple(p.at)
        p.step(1 / fps, press=True, fire=("original", "ours"))
        first.append([between(d, aim_at(clicked)) for d, _ in p.got])
        for _ in range(later):
            frame += 1
            while report < frame * 1000 // fps:
                p.report(*move(report), buttons=2 * LEFT if _ == 0 else 0)
                report += 1
            p.step(1 / fps, fire=("original", "ours"))
            after.append([between(d, aim_at(p.at)) for d, _ in p.got])
        if n % 3 == 2:  # back to the middle, so that the pitch keeps clear of its limit
            p = Player(m, **options)
            report, frame = 0, 0
    return first, after


def exact(call):
    m = call.machine
    for fps in (60, 144, 240, 500):
        first, after = turning(m, fps, shots=9)
        worst = max(b for _, b in first), max(b for _, b in after)
        assert max(worst) < 0.001, f"{fps} fps: {worst} degrees off"
        assert max(a for a, _ in after) > 0.95 * 500 / fps, "the original should be a frame behind"
        assert max(a for a, _ in first) > 0.5 * 500 / fps, "the original should be behind the press"

    # the settings, sights and inversion that turn the view turn the shot
    for options, degrees, invert in ((dict(sensitivity=6.0), 6 * view.UNIT, 0), (dict(invert=1), DEGREES, 1),
                                     (dict(ads=0.5, iron=1, percent=1.0), DEGREES / 2, 0)):
        p = Player(m, **options)
        p.report(300, 40)
        p.step()
        p.report(100, -60, LEFT)
        p.report(500, 90)
        p.step(press=True, fire=("ours",))
        off = between(p.got[0][0], aim_at((400, -20), degrees=degrees, invert=invert))
        assert off < 0.001, f"{options}: {off} degrees off"

    # sway or recoil on the camera, and the spread, are the same as before, only turned with it
    p = Player(m, offset=(0.02, 0.0, 0.01), spread=3.0)
    p.report(200, 0, LEFT)
    p.report(300, 0)
    p.step(press=True, fire=("original", "ours"))
    (was, _), (now, _) = p.got
    turn = math.radians(-200 * DEGREES)
    want = was[0] * math.cos(turn) - was[1] * math.sin(turn), was[0] * math.sin(turn) + was[1] * math.cos(turn), was[2]
    assert between(now, want) < 0.0005 and between(was, direction(0, 0)) > 0.9
    assert p.got[0][1] == p.got[1][1], "it starts at the eye"

    # which button: the one that shoots, once a press has shown it, among others that go down in the same frame
    p = Player(m)
    p.report(100, 0, X1)
    p.step(press=True, fire=("ours",))
    p.report(100, 0, 2 * X1)
    p.step()
    p.report(100, 0, RIGHT)
    p.report(100, 0, X1)
    p.report(100, 0, LEFT)
    p.step(press=True, fire=("ours",))
    assert between(p.got[0][0], aim_at((400, 0))) < 0.001, "another button's time was taken"

    # a turn down takes back recoil first: only the rest of it shows
    for before, after, left in ((100, 200, 0.0), (300, 100, math.radians(300 * DEGREES) - 0.05)):
        p = Player(m)
        p.w.f32(m.u64(m.u64(view.look.WORLD + 8) + 0xA0) + 0x88, 0.05)
        p.report(0, before, LEFT)
        p.report(0, after)
        p.step(press=True, fire=("ours",))
        off = between(p.got[0][0], direction(-left, 0.0))
        assert off < 0.001, f"with recoil, {before} counts down: {off} degrees off"
    # up to the limit of the pitch
    p = Player(m, limit=0.5)
    p.report(0, -20000, LEFT)
    p.step(press=True, fire=("ours",))
    assert between(p.got[0][0], direction(0.5, 0)) < 0.001, "past the limit of the pitch"

    # a stick: this frame's look
    p = Player(m, stick=(0.9, -0.4))
    p.step(0.016, fire=("original", "ours"), stick=True)
    pitch, _, yaw = p.angles()
    assert between(p.got[1][0], direction(pitch, yaw)) < 0.001 and between(p.got[0][0], direction(pitch, yaw)) > 0.3

    # when no look turned the view in this frame, the limits of the yaw aren't known, or the shot is another player's
    p = Player(m)
    for change in (lambda: p.w.u32(p.timer + view.FRAME_COUNTER, 999), lambda: p.w.u8(p.beautifier + 0xD0, 1), lambda: p.w.u8(p.strategy + 0x54, 1)):
        p = Player(m)
        p.report(300, 0)
        run = p.run

        def late(name, *args):
            if name.startswith("?ComputeLookAngles"):
                change()
            run(name, *args)
        p.run = late
        p.step(fire=("original", "ours"))
        assert p.got[0] == p.got[1], "it should stay the original's"
    view.done(m)


def projectile(call):
    m = call.machine
    p = Player(m, iron=1, percent=1.0)
    p.report(1000, -200, LEFT)
    p.report(700, 0)
    p.step(press=True, fire=("projectile",))
    want = aim_at((1000, -200))
    d, pos = p.got[0]
    assert between(d, want) < 0.001 and max(abs(a - e - 0.8 * b) for a, e, b in zip(pos, EYE, want)) < 1e-4, (d, pos, want)
    view.done(m)


# --- P0103
TRIGGER, BUSY = "?UpdateTrigger@SWeaponImpl@CWeapon@@QEAAXPEAVCPawn@@M@Z", "?UpdateBusyTime@CEquipmentBase@@QEAAXXZ"
CYCLE = "?Update@CGOStateEquipment@@UEAAXPEAVIGOStateContext@@M@Z"
DURATION = "?GetDuration@CGOStateEquipment@@AEBAMPEAVCEquipmentBase@@PEAVCPawn@@@Z"
TRACK = "?Update@CGOStateMachineTrack@@QEAAXPEAVIGOStateContext@@PEAUSGOStateActivationContext@@M@Z"
READY = "?IsReadyToUse@CEquipmentBase@@IEAA_NM@Z"
START, STOP, FIRE, NEVER = 0x121ADE93, 0x45009466, 0x66068F29, 0xFFFFFFFF
FPS = (30, 60, 144, 240, 500)
TRY, BEGIN, SHOOT, NOTHING, DRIVER, INFO, CLONE = (0x5FF5A0 + 2 * i for i in range(7))  # stand-ins: test_game_shot's room for answers
f32 = shot.f32


def code(*parts):
    """a function that makes calls one after another: (address, rcx, rdx, r8), or bytes between them"""
    out = b"\x48\x83\xEC\x28"
    for p in parts:
        if isinstance(p, tuple):
            va, *args = p
            for op, a in zip((b"\x48\xB9", b"\x48\xBA", b"\x49\xB8"), args):
                out += op + struct.pack("<Q", a)
            out += b"\x48\xB8" + struct.pack("<Q", va) + b"\xFF\xD0"
        else:
            out += p
    return out + b"\x48\x83\xC4\x28\xC3"


class Gun(weapon.Scene):
    """A weapon and the shipped states around its shots (weapons.gosm.xml): Idle asks for a shot when the trigger's signal
    comes, FireBullets shoots when it begins, lasts the weapon's cycle and starts again or, at 99% of it, lets go. The track,
    the trigger, the busy time and the state's duration are the game's code; what they call for the shot itself is not."""

    def __init__(self, m, rate, fps, enhanced=True, mode=0, now=100.0, ammo=100000):
        at = lambda name: m.recon.exports[name] if enhanced else m.vas[name][0]  # noqa: E731
        self.m, self.at, self.fps, self.mode = m, at, fps, mode
        m.reset()
        w = World(m)
        super().__init__(w, mode=mode, now=now, frame=1 / fps, GetUseRate=float(rate), GetBusyDuration=60 / rate)
        w.f32(self.props + 0x74, rate)
        w.write(self.impl + 0x104, struct.pack("<i", ammo))
        w.f32(self.impl + 0x250, 9.0)
        vtable = m.u64(self.weapon)
        w.u64(vtable + 8, INFO)
        self.info = w.alloc(struct.pack("<QI4xQQQ", 0, 6, 0, 0, 0x77))
        self.shots, self.pending, self.now, self.start, self.n = [], [], now, now, 0

        m.use(weapon.FAKES | {
            TRY: self.try_, BEGIN: lambda r: int(self.first or not self.mode), SHOOT: self.shoot, NOTHING: lambda r: 0, CLONE: self.clone, 0x5FF1E2: lambda r: self.driver, INFO: lambda r: self.info,
            "?GetClassHierarchyInfo@CWeapon@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": lambda r: self.info,
            "?GetClassHierarchyInfo@CGadget@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": lambda r: self.info - 0x20,
            "?Signal@CGOStateMachineDriver@@QEAAXVCStringID@@@Z": lambda r: self.pending.append(struct.unpack("<I", r.read(r.arg(1), 4))[0])}, None,
            {"GetSystemMetrics": lambda r: 0})
        self.flag, self.duration = w.alloc(bytes(8)), w.alloc(bytes(8))
        states = w.alloc(bytes(0xD0))  # policy 0: the weapon's cycle
        ask = w.alloc(code((m.vas[READY][0], self.weapon, 0), b"\xA2" + struct.pack("<Q", self.flag), (TRY,)))
        shoot = w.alloc(code((BEGIN,), b"\x84\xC0\x74\x16", (at(BUSY), self.weapon), (at(DURATION), states, self.weapon, self.pawn),
                             b"\x48\xB8" + struct.pack("<Q", self.duration) + b"\xF3\x0F\x11\x00", (SHOOT,)))
        for at_ in (ask, shoot):  # the emulator may still have what was there before
            m.mu.ctl_remove_cache(at_, at_ + 200)
        event = lambda fn, begin=0: w.alloc(struct.pack("<QI4xQ4B4x", w.alloc(struct.pack("<6Q", 0, 0, 0, fn, 0, NOTHING)), 1000, 0, 0, 0, begin, 0))  # noqa: E731

        def state(name, looping):
            a = w.alloc(bytes(0xD0))
            m.call(m.vas["??0CGOState@@IEAA@_N@Z"][0], [a, 0], "ptr")
            w.u32(a + 8, 1000)
            w.write(a + 0x78, struct.pack("<fI", 0.0 if looping else 60 / rate, name))
            w.u8(a + 0x80, looping)
            return a
        self.idle, self.firing = state(1, 1), state(2, 0)
        vtable = bytearray(m.read(m.u64(self.firing), 0x90))
        struct.pack_into("<Q", vtable, 0x28, at(CYCLE))
        base = m.vas["?Activate@CGOState@@UEAAXPEAVIGOStateContext@@PEAUSGOStateActivationContext@@@Z"][0]
        slot = vtable.index(struct.pack("<Q", base))
        pause = w.alloc(b"\x48\x83\xEC\x28\x48\xB8" + struct.pack("<Q", base) + b"\x48\x89\x4C\x24\x20\xFF\xD0\x48\x8B\x44\x24\x20" +
                        b"\xC6\x80\x81\x00\x00\x00\x01\x48\x83\xC4\x28\xC3")  # as CGOStateAnim::Activate does last
        m.mu.ctl_remove_cache(pause, pause + 64)
        struct.pack_into("<Q", vtable, slot, pause)
        struct.pack_into("<Q", vtable, 0x10, CLONE)
        w.u64(self.firing, w.alloc(bytes(vtable)))
        w.f32(self.firing + 0xB8, 9.0)  # so long it waits for its animation
        link = lambda signal, lo, hi, to=0, does=0: struct.pack("<ffiIIffIQQiB3x", 0, 0, -1, 0, signal, lo, hi, 0, to, does, 0, 0)  # noqa: E731
        w.write(self.idle + 0x18, w.vector([link(START, 0, 1, 0, event(ask)), link(FIRE, 0, 1, self.firing)]))
        w.write(self.firing + 0x18, w.vector([link(NEVER, 0, 0, self.firing), link(NEVER, 0, 0, 0, event(shoot, 1)), link(STOP, .99, 1, self.idle)]))
        self.track = w.alloc(bytes(0xD0))
        m.call(m.vas["??0CGOStateMachineTrack@@IEAA@VCStringID@@@Z"][0], [self.track, struct.pack("<I", 5)], "ptr")
        w.write(self.track + 0x38, w.vector([bytes(4)], 8))
        w.u32(self.track + 0x40, 0)
        w.u64(self.track + 0x28, self.idle)
        w.write(self.track + 0x48, w.vector([struct.pack("<IIB3x", START, STOP, 0)]))  # LatchingSignal
        self.driver = w.alloc(bytes(0x18) + struct.pack("<QQ", w.alloc(struct.pack("<Q", self.track)), 1))
        self.context, self.first, self.queued = w.alloc(bytes(0x40)), True, []

    def clone(self, r):  # of FireBullets, for each shot: 180A864D0
        state = bytearray(r.read(r.arg(0), 0xD0))
        struct.pack_into("<I", state, 8, 1000)  # it is never freed
        struct.pack_into("<fi", state, 0x40, 0.0, 0)
        r.write(r.arg(1), struct.pack("<Q", self.w.alloc(bytes(state))))
        return r.arg(1)

    def push(self, signal):  # while the track runs
        m, at = self.m, self.track + 0x38
        data, n, _ = struct.unpack("<QII", m.read(at, 16))
        m.write(data + 4 * n, struct.pack("<I", signal))
        m.write(at + 8, struct.pack("<I", n + 1))

    def try_(self, r):
        if self.m.read(self.flag, 1)[0]:
            self.push(FIRE)
        return 0

    def shoot(self, r):
        self.shots.append(round(self.now - self.start, 6))
        if self.first or not self.mode:
            r.write(self.m.u64(self.track + 0x28) + 0x78, r.read(self.duration, 4))
        self.first = False
        r.write(self.impl + 0x250, bytes(4))
        if not self.mode:  # SWeaponImpl::Shoot and UseImpl
            r.write(self.impl + 0x24C, b"\1")
            r.write(self.m.u64(self.track + 0x48) + 8, b"\0")
            self.push(STOP)
        return 0

    def pull(self, value):
        self.m.call(self.at(TRIGGER), [self.impl, self.pawn, ("f", value)], "void")

    def frame(self, value):
        m, w = self.m, self.w
        dt = f32(1 / self.fps)
        self.n += 1
        self.now = self.start + self.n / self.fps
        timer = m.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"))
        w.u32(timer + 8, self.n)
        w.write(timer + 0x38, struct.pack("<dd", self.now, self.now))
        if m.u64(self.track + 0x28) == self.idle:
            self.first = True
        m.calls, self.pending = [], []
        self.pull(value)
        for signal in self.pending:
            m.call(m.vas["?Signal@CGOStateMachineTrack@@QEAAXAEBVCStringID@@@Z"][0], [self.track, struct.pack("<I", signal)], "void")
        m.call(self.at(TRACK), [self.track, self.context, self.context, ("f", dt)], "void")
        w.f32(self.impl + 0x250, struct.unpack("<f", m.read(self.impl + 0x250, 4))[0] + dt)
        w.u8(m.u64(self.track + 0x28) + 0x81, 0)  # the animation has started


def played(m, rate, fps, seconds, down, enhanced=True, **how):
    """the times of the shots, for a trigger that is down when down(time) says so, or down(time, gun)"""
    g = Gun(m, rate, fps, enhanced, **how)
    takes = down.__code__.co_argcount
    for n in range(round(seconds * fps)):
        t = (n + 1) / fps
        g.frame(1.0 if (down(t, g) if takes == 2 else down(t)) else 0.0)
    return g.shots


def on_time(shots, rate, fps, what):
    for n, t in enumerate(shots):
        late = t - shots[0] - n * 60 / rate
        # the state lets go at 99% of the cycle, which the next shot makes up for
        assert -0.6 / rate - 0.002 < late < 1 / fps + 0.002, f"{what} at {fps} fps: shot {n} comes {late:.4f} s after the weapon was ready: {shots}"


def impatient(t, g):  # lets go after each shot and holds the button down again soon after
    return not g.shots or t - g.shots[-1] > 0.05


def semi(call):
    m = call.machine
    for fps in FPS:
        for rate in (110, 225, 280, 380):
            shots = played(m, rate, fps, 2.5, impatient)
            on_time(shots, rate, fps, f"{rate} a minute")
            assert len(shots) >= int((2.5 - 2 / fps) * rate / 60), f"{rate} at {fps} fps: {len(shots)} shots"
    slow = played(m, 380, 30, 2.5, impatient, enhanced=False)
    assert 60 * (len(slow) - 1) / (slow[-1] - slow[0]) < 310, f"the original should lose a frame for each shot: {slow}"

    for fps in FPS:
        # a second click that is over before the weapon is ready
        double = lambda t: t < 0.04 or 0.09 < t < 0.135  # noqa: E731
        shots, original = played(m, 380, fps, 0.6, double), played(m, 380, fps, 0.6, double, enhanced=False)
        assert len(shots) == 2 and len(original) == 1, f"{fps} fps: {shots}, the original {original}"
        on_time(shots, 380, fps, "a click ahead")
        # clicks faster than the weapon: its own rate, never more
        shots = played(m, 380, fps, 3.0, lambda t: t * 9 % 1 < 0.5)
        on_time(shots, 380, fps, "nine clicks a second")
        assert len(shots) in (19, 20), f"{fps} fps: {len(shots)} shots"
        # slower: each at once, as in the original
        slow = lambda t: 0.1 < t % 0.5 < 0.2  # noqa: E731
        shots = played(m, 380, fps, 2.0, slow)
        assert shots == played(m, 380, fps, 2.0, slow, enhanced=False) and len(shots) == 4, f"{fps} fps: {shots}"
        assert abs(shots[0] - 0.1) < 1.01 / fps, "a shot should come with its press"
        # held: one shot
        assert len(played(m, 380, fps, 0.6, lambda t: True)) == 1, "one shot for one press"
        # automatic, held: at its rate, which the original only has when the cycle is a number of frames
        for rate in (600, 857):
            shots, original = (played(m, rate, fps, 1.0, lambda t: True, enhanced=e, mode=1) for e in (True, False))
            on_time(shots, rate, fps, f"{rate} a minute, automatic")
            assert len(original) <= len(shots), f"{rate} at {fps} fps: {shots}, the original {original}"
            if (fps, rate) == (30, 857):
                assert len(original) < 0.75 * len(shots), f"the original should lose the rest of each frame: {original}"
    # the press isn't kept for a weapon that can't shoot in time
    assert len(played(m, 380, 144, 0.6, lambda t: t < 0.04 or 0.09 < t < 0.135, ammo=0)) == 1
    # one that is worked by hand between two shots: until the shot has come, but no longer than a second
    for ready, comes, until in ((0.3, 0.6, 0.6), (0.3, 9.0, 1.12), (9.0, 9.0, 1.12)):
        g = Gun(m, 110, 60, mode=2)
        down = []
        for n in range(90):
            t = (n + 1) / 60
            g.w.u8(g.impl + 0x24D, t > ready)
            if abs(t - comes) < 0.005:
                g.w.u8(g.impl + 0x24C, 1)
            g.w.f32(g.weapon + 0x80, 0.0)
            g.m.calls, g.pending = [], []
            timer = m.u64(g.w.va("?ms_instance@CTimer@@1PEAV1@EA"))
            g.w.write(timer + 0x38, struct.pack("<dd", 100 + t, 100 + t))
            m.call(g.at(TRIGGER), [g.impl, g.pawn, ("f", 1.0 if 0.1 < t < 0.15 else 0.0)], "void")
            if m.read(g.impl + 0x24B, 1) == b"\1":
                down.append(t)
        assert down[0] < 0.12 and abs(down[-1] - until) < 0.05, f"the press waits from {down[0]} to {down[-1]}"


def together(call, done=[]):  # the four functions only work together, so one check is for all
    if not done:
        semi(call)
        done.append(True)


# --- P0160
DRIVER_UPDATE, SIGNAL = "?Update@CGOStateMachineDriver@@QEAAXM@Z", "?Signal@CGOStateMachineDriver@@QEAAXVCStringID@@@Z"


class Automatic(Gun):
    """The same with an automatic weapon and the trigger's button as the raw input thread reports it, under the driver"""

    def __init__(self, m, rate, fps, enhanced=True, jitter=0.0, seed=1):
        super().__init__(m, rate, fps, enhanced, mode=1)
        for va in (m.vas[SIGNAL][0], m.by_original.get(m.vas[SIGNAL][0])):
            m.fakes.pop(va, None)
        self.w.u8(self.driver, 1)
        self.w.u64(self.driver + 0x28, self.context)
        self.w.write(m.vas["s_timerVar"][0], struct.pack("<qqd", 0, 0, 1 / CLOCK))
        self.rng, self.jitter, self.time, self.button, self.frames = random.Random(seed), jitter, 0.0, 0, []

    def ours(self, name, *args):
        return self.m.call(self.m.recon.exports[name], args, "u64")

    def step(self, events):
        m, w = self.m, self.w
        dt = f32(self.rng.uniform(1 - self.jitter, 1 + self.jitter) / self.fps)
        start, self.time, self.n = self.time, self.time + dt, self.n + 1
        self.now = self.start + self.time
        seen = self.button
        for t, down in events:
            if start < t <= self.time:
                self.ours("?Process@RawInput@@YAXPEBURAWINPUT@@I_J_N@Z", w.alloc(moved(buttons=LEFT if down else 2 * LEFT)), 1, round(t * CLOCK), 1)
                self.button = down
                seen = seen or down  # a click shows for a frame (RawInput::Switch)
        self.ours("?SetGameMotion@RawInput@@YAXAEBUGameMotion@1@@Z", w.alloc(struct.pack("<3qB7x", 0, 0, 0, 1)))
        w.write(m.recon.exports["s_frameEnd"], struct.pack("<d", self.time))
        w.write(m.recon.exports["s_frameLength"], struct.pack("<d", dt))
        timer = m.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"))
        w.u32(timer + 8, self.n)
        w.write(timer + 0x38, struct.pack("<ddd", self.now, self.now, dt))
        if m.u64(self.track + 0x28) == self.idle:
            self.first = True
        m.calls = []
        value = self.button or (seen if any(d for t, d in events if start < t <= self.time) else 0)
        m.call(self.at(TRIGGER), [self.impl, self.pawn, ("f", float(value))], "void")
        m.call(self.at(DRIVER_UPDATE), [self.driver, ("f", dt)], "void")
        w.f32(self.impl + 0x250, struct.unpack("<f", m.read(self.impl + 0x250, 4))[0] + dt)
        w.u8(m.u64(self.track + 0x28) + 0x81, 0)  # the animation has started
        self.frames.append((start, self.time))


def burst(m, rate, fps, events, seconds, **how):
    g = Automatic(m, rate, fps, **how)
    while g.time < seconds:
        g.step(events)
    return g


def bursts(call):
    m, rng, wrong = call.machine, random.Random(4), 0
    for fps in FPS:
        for rate in (600, 857):
            for _ in range(8):
                press = rng.uniform(0.1, 0.14)
                release = press + rng.uniform(0.004, 0.45)
                left = (release - press) * rate / 60 % 1
                if min(left, 1 - left) < 0.05:  # the state lets go at 99% of the cycle
                    continue
                want = [press + n * 60 / rate for n in range(int((release - press) * rate / 60) + 1)]
                events = [(press, 1), (release, 0)]
                g = burst(m, rate, fps, events, 0.75, jitter=0.1)
                assert len(g.shots) == len(want), f"{rate} a minute at {fps} fps, {press} to {release}: {len(g.shots)} shots instead of {len(want)}"
                for shot_, due in zip(g.shots, want):
                    start, end = next(f for f in g.frames if abs(f[1] - shot_) < 2e-6)
                    assert start - 1e-4 < due <= end + 1e-4, f"{rate} at {fps} fps: the shot due at {due} comes in the frame from {start} to {end}"
                wrong += len(burst(m, rate, fps, events, 0.75, jitter=0.1, enhanced=False).shots) != len(want)
        # two bursts, the second soon after the first
        g = burst(m, 600, fps, [(0.101, 1), (0.247, 0), (0.371, 1), (0.583, 0)], 0.75)
        assert len(g.shots) == 5, f"{fps} fps: {g.shots}"
    # all of it in one long frame
    for fps, press, release, want in ((2, 0.55, 0.86, 4), (4, 0.51, 0.72, 3), (2, 0.55, 0.60, 1)):
        g = burst(m, 600, fps, [(press, 1), (release, 0)], 1.6)
        assert len(g.shots) == want, f"{fps} fps, {press} to {release}: {g.shots}"
    assert wrong > 3, "the original should depend on the frames"
    # paused in the frame of the release: the states don't move on, and the weapon is told in the next
    g = burst(m, 600, 60, [(0.101, 1)], 0.2)
    g.at = lambda name: m.vas[TRACK][0] + 0x1000000 if name == DRIVER_UPDATE else m.recon.exports[name]
    call_ = m.call
    m.call = lambda va, args, ret: None if va == m.vas[TRACK][0] + 0x1000000 else call_(va, args, ret)
    try:
        g.step([(g.time + 0.005, 0)])
        assert m.read(g.impl + 0x24B, 1) == b"\1"
        g.step([])
        assert m.read(g.impl + 0x24B, 1) == b"\0", "the trigger stays down"
    finally:
        del m.call


# --- P0163
STATE_BEGINS = "?Activate@CGOState@@UEAAXPEAVIGOStateContext@@PEAUSGOStateActivationContext@@@Z"
STATE_RUNS = "?Update@CGOState@@UEAAXPEAVIGOStateContext@@M@Z"


class Enemy(Gun):
    """An automatic weapon of the AI: nobody updates a trigger, its shooting asks the state machine itself"""

    def pull(self, value):
        self.pending.append(START)


def enemy(call):  # P0161
    m = call.machine
    for rate in (600, 857):
        for enhanced in (True, False):
            counts = {}
            for fps in FPS:
                g = Enemy(m, rate, fps, enhanced, mode=1)
                m.write(m.recon.exports["?g_trigger@@3UTriggerState@@A"], bytes(56))
                for _ in range(round(2.5 * fps)):
                    g.frame(0.0)
                counts[fps] = (len(g.shots) - 1) / (g.shots[-1] - g.shots[0]) * 60
            if enhanced:
                assert all(abs(c - rate) < 0.012 * rate for c in counts.values()), f"an enemy's weapon of {rate}: {counts}"
            else:
                assert min(counts.values()) < 0.97 * rate, f"the original should depend on the frame rate: {counts}"


def lost_time(call):
    """A state of half a second whose animation starts after its first update, or after some more"""
    m = call.machine

    def run(fps, enhanced, waits=1, begins=True):
        m.reset()
        w = World(m)
        at = lambda name: m.recon.exports[name] if enhanced else m.vas[name][0]  # noqa: E731
        va = w.alloc(b"\xCD" * 0xD0)  # the game's heap isn't cleared
        m.call(m.vas["??0CGOState@@IEAA@_N@Z"][0], [va, 0], "ptr")
        w.f32(va + 0x78, 0.5)
        if begins:
            m.call(at(STATE_BEGINS), [va, 0, 0], "void")
        n = 0
        while struct.unpack("<I", m.read(va + 0x44, 4))[0] == 0:
            w.u8(va + 0x81, n < waits)
            m.call(at(STATE_RUNS), [va, 0, ("f", f32(1 / fps))], "void")
            n += 1
        return n
    for fps in FPS:
        whole = fps // 2
        assert run(fps, True) in (whole, whole + 1) and run(fps, True) == run(fps, True, waits=0), f"{fps} fps: {run(fps, True)} frames"
        assert run(fps, False) == run(fps, False, waits=0) + 1, "the original loses the frame"
        assert run(fps, True, waits=3) == run(fps, True, waits=0) + 3, "a longer wait is one"
        assert run(fps, True, begins=False) == run(fps, False), "a state that never began"


faithful = {}
for c in weapon.CASES:
    faithful.setdefault(c["name"], c)

# asked once more by ours
QUIET = shot.FAKES | {"?GetInputListener@CPawn@@QEAAAEAVCPawnInputListener@@XZ": lambda r: r.m.u64(shot.spread.MORE + 48),
                      "?GetEffectiveData@CPawn@@QEBAAEBVCPawnDataContainer@@XZ": lambda r: r.m.u64(shot.spread.MORE + 32)}
CASES = [
    {"name": SETUP, "ret": "void", "fakes": QUIET, "imports": shot.IMPORTS, "same": shot.INPUTS[:30]},
    {"name": SETUP, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": exact},
    {"name": TRIGGER, "ret": "void", "fakes": weapon.FAKES, "imports": {"GetSystemMetrics": lambda r: 0}, "check": together, "same": faithful[TRIGGER]["inputs"]},
    {"name": BUSY, "ret": "void", "fakes": weapon.FAKES, "check": together, "same": faithful[BUSY]["inputs"]},
    {"name": DURATION, "ret": "float", "check": together}, {"name": CYCLE, "ret": "void", "check": together}, {"name": CYCLE, "ret": "void", "check": enemy}, {"name": TRACK, "ret": "void", "check": together},
    {"name": DRIVER_UPDATE, "ret": "void", "check": bursts},
    {"name": PROJECTILE, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": projectile},
    {"name": STATE_BEGINS, "ret": "void", "check": lost_time}, {"name": STATE_RUNS, "ret": "void", "check": lost_time}]
