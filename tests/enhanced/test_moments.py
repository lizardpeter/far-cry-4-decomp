"""P0158, P0164: keys, buttons and pads count from when they went down to when they went up. P0159: steering in the air. P0162:
sprints and jumps.

A player is followed from the raw input thread's reports to where the pawn has gone: the keyboard, the controller's `move`
signal and CPawnInputListener::UpdateSpeed are the game's code, what is around them stand-ins.
"""
import random
import struct

import test_engine_inputcontroller as controller
import test_raw_input as raw
from harness import World
from session import Session
from test_raw_input import BREAK, key, state

SPEED, UPDATE = "?UpdateSpeed@CPawnInputListener@@AEAAXM@Z", "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z"
AIR = "?update@CHkPhysCharacterStateInAir@@UEAAXAEAVhkpCharacterContext@@AEBUhkpCharacterInput@@AEAUhkpCharacterOutput@@@Z"
VALUE = "?GetInputValue@DirectInputKeyboard@HID@@UEAAMEW4FrameIndex@InputDriver@2@@Z"
W, A, S, D, RUN = 0x11, 0x1E, 0x1F, 0x20, 0x2A  # scan codes
USAGE = {W: 0x1A, A: 4, S: 0x16, D: 7, RUN: 0xE1}
MOVE, SPRINTS, SPRINT_ENDS = 0xEF3E3778, 0xEF8055B7, 0x705E01C7
WALK, ACCEL, DECEL, SPRINT = 4.0, 25.0, 30.0, 6.4  # the player's pawn, but for the last
CLOCK = 10_000_000
FPS = (30, 60, 144, 240, 1000)
now = {}


def set_sprinting(r, on):
    va = r.m.u64(r.m.u64(r.arg(0) + 0x188) + 0x70) + 0x1E0 + 9
    r.write(va, bytes([r.read(va, 1)[0] & 0xFE | on]))
    r.write(r.arg(0) + 0x110, bytes(4))  # how long the sprint has lasted; faster than a walk with 0 here ends it


def start_sprint(r):
    set_sprinting(r, 1)


def cancel_sprint(r):
    set_sprinting(r, 0)
    for at in (0x158, 0x10C) + ((0x159,) if r.arg(1) & 0xFF else ()):
        r.write(r.arg(0) + at, b"\0")


FAKES = {k: v for k, v in (raw.CASES[0].get("fakes") or {}).items()} | controller.FAKES | {
    "?GetControl@InputMapper@HID@@QEBAPEAVAbstractInput@Controls@2@K@Z": lambda r: now["controls"][r.arg(1) & 0xFF],
    "?GetEquippedWeapon@CInventoryViewPawn@@QEBAPEAVCWeapon@@XZ": lambda r: 0,
    "?GetEquippedGadget@CInventoryViewPawn@@QEBAPEAVCGadget@@XZ": lambda r: 0,
    # the states that allow a sprint
    "?BelongsToGroup@CGOStateMachineDriver@@QEBA_NVCStringID@@@Z": lambda r:
        r.read(r.arg(1), 4) == struct.pack("<I", 0xDA291519),
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": lambda r: 0,
    "?IsBehindCover@CPawn@@QEBA_NXZ": lambda r: 0, "?IsInsane@CPawn@@QEBA_NXZ": lambda r: 0,
    "?HasBonusOfType@CBonusPlanOwner@@QEBA_NW4EBonusAttribute@@@Z": lambda r: 0,
    "?GetFramesSinceLastCollision@CPawn@@QEBAIXZ": lambda r: 100,
    "?GetFrontVector@CPawnBody@@QEBAXAEAV?$ndVec_tpl@M$02@@@Z": lambda r: r.write(r.arg(1), struct.pack("<3f", 0, 1, 0)),
    "?CanStartSprinting@CPawnInputListener@@AEBA_NXZ": lambda r: now["sprint"],
    "?StartSprinting@CPawnInputListener@@AEAAXXZ": start_sprint, "?CancelSprinting@CPawnInputListener@@AEAAX_N0@Z": cancel_sprint,
    0x5FF1F8: lambda r: 0}
del FAKES["?GetFrameGameTime@CTimer@@QEBAMXZ"]  # the player's timer has it
IMPORTS = {**raw.IMPORTS, **controller.IMPORTS}


class Player(raw.Game):
    def __init__(self, m, fps, enhanced=True, jitter=0.0, air=0, seed=3, sprint=0):
        m.use(FAKES, None, IMPORTS)
        m.reset()
        now.update(controls={}, sprint=sprint)
        w = World(m)
        w.write(m.vas["s_timerVar"][0], struct.pack("<qqd", 0, 0, 1 / CLOCK))
        super().__init__(w)
        self.device("Keyboard")
        assert self.acquire()
        self.enhanced, self.fps, self.jitter, self.rng = enhanced, fps, jitter, random.Random(seed)
        self.time, self.events, self.at = 0.0, [], [0.0, 0.0]

        def axis(plus, minus=0xFF):  # what the original's Or and Neg of two keys come to
            get = lambda k: b"\x48\xB9" + struct.pack("<Q", self.obj) + b"\xBA" + struct.pack("<I", USAGE.get(k, 0xF0)) + \
                b"\x45\x31\xC0\x48\xB8" + struct.pack("<Q", m.recon.exports[VALUE]) + b"\xFF\xD0"  # noqa: E731
            body = b"\x48\x83\xEC\x38" + get(minus) + b"\xF3\x0F\x11\x44\x24\x28" + get(plus) + \
                b"\xF3\x0F\x5C\x44\x24\x28\x48\x83\xC4\x38\xC3"
            at = w.alloc(body)
            m.mu.ctl_remove_cache(at, at + len(body))
            return w.alloc(struct.pack("<Q", w.alloc(bytes(0x48) + struct.pack("<Q", at))))
        now["controls"] = {0: axis(W, S), 1: axis(D, A), 2: axis(RUN)}
        self.control = controller.scene([controller.binding(controller.PAIR, 0, 1)], [controller.binding(controller.PRESSED, 2)],
                                        [controller.binding(controller.RELEASED, 2)])(w)[0]
        blocs = m.u64(self.control + 0x1B8)
        for i, signal in enumerate((MOVE, SPRINTS, SPRINT_ENDS)):
            w.u32(blocs + 0x20 * i + 0x10, signal)
        self.ran = 0.0

        data = bytearray(0x1200)
        body, skills = 0x10, 0x1E0
        f = lambda at, *v: struct.pack_into(f"<{len(v)}f", data, at, *v)  # noqa: E731
        f(body + 0x7C, WALK, 1.0, 0.5, 0.3, ACCEL / WALK, DECEL / WALK)
        f(body + 0x98, 1.0, 1.0)
        f(skills + 0x1BC, 1.0, 1.0)
        f(0x600 + 0x6C, 1.0)
        f(0xB30, 1.15, 16.0, 16.0)
        struct.pack_into("<I", data, 0x86C, 3 if air else 0)
        vtable = w.alloc(bytes(0x100) + struct.pack("<Q", 0x5FF1F8))
        proxy = w.alloc(struct.pack("<QI4xQ", 5, 3, 0x777000))
        pawn = bytearray(0x200)
        struct.pack_into("<QQ", pawn, 0, vtable, proxy)
        struct.pack_into("<Q", pawn, 0x70, w.alloc(bytes(data)))
        self.data = struct.unpack_from("<Q", pawn, 0x70)[0]
        listener = bytearray(0x1B0)
        struct.pack_into("<ff", listener, 0xF0, SPRINT, SPRINT)
        struct.pack_into("<Q", listener, 0x188, w.alloc(bytes(pawn)))
        self.listener = w.alloc(bytes(listener))

    def press(self, time, code, down):
        self.events.append((time, code, down))
        self.events.sort()

    def step(self):
        m, w = self.m, self.w
        dt = self.rng.uniform(1 - self.jitter, 1 + self.jitter) / self.fps
        end = self.time + dt
        while self.events and self.events[0][0] <= end:
            t, code, down = self.events.pop(0)
            state["clock"] = round(t * CLOCK) - 1
            self.input(key(code, 0 if down else BREAK))
        self.time = end
        w.write(self.timer + 0x48, struct.pack("<dd", dt, dt))
        w.write(m.recon.exports["s_frameEnd"], struct.pack("<d", end))
        w.write(m.recon.exports["s_frameLength"], struct.pack("<d", dt))
        self.frame()
        shown = [self.value(USAGE[p]) - self.value(USAGE[n]) for p, n in ((W, S), (D, A))]
        runs = self.value(USAGE[RUN])
        w.write(controller.WORLD, struct.pack("<f4xf4xf4B", *shown, runs, runs > 0, runs > self.ran, runs < self.ran, 0))
        self.ran = runs
        m.calls = []
        m.call(m.recon.exports[UPDATE], [self.control, 0, 1], "void")
        for c in m.calls:
            signal = struct.unpack("<I", c[1][:4])[0] if c[0] == "Execute" else 0
            if signal == MOVE:  # ProcessMove
                w.write(self.listener + 0xFC, c[1][4:12])
            elif signal == SPRINTS:  # as Execute and CancelSprinting
                w.u8(self.listener + 0x158, 1)
                w.f32(self.listener + 0x134, 0.5)
            elif signal == SPRINT_ENDS:
                w.write(self.listener + 0x158, bytes(2))
                w.u8(self.data + 0x1E0 + 9, 0)
                w.u32(self.listener + 0x110, 0)
        if m.read(self.data + 0x1E0 + 9, 1)[0] & 1:  # as UpdateTerminalListener
            w.f32(self.listener + 0x110, struct.unpack("<f", m.read(self.listener + 0x110, 4))[0] + dt)
        m.call(m.recon.exports[SPEED] if self.enhanced else m.vas[SPEED][0], [self.listener, ("f", dt)], "void")
        v = struct.unpack("<2f", m.read(self.data + 0x400 + 0x148, 8))
        self.at = [p + s * dt for p, s in zip(self.at, v)]
        return v


def walk(m, fps, keys, seconds, **how):
    p = Player(m, fps, **how)
    for k in keys:
        p.press(*k)
    while p.time < seconds:
        p.step()
    return p.at


def far(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def exact(call):
    m = call.machine
    how_far = {}
    stories = {  # (time, key, down)
        "a tap of 40 ms": [(0.1031, W, 1), (0.1431, W, 0)],
        "a tap of 5 ms": [(0.1031, D, 1), (0.1081, D, 0)],
        "two taps in one frame": [(0.1010, W, 1), (0.1060, W, 0), (0.1110, W, 1), (0.1160, W, 0)],
        "from one side to the other": [(0.1031, A, 1), (0.3517, A, 0), (0.3579, D, 1), (0.6123, D, 0)],
        "round a corner": [(0.1031, W, 1), (0.3517, D, 1), (0.5179, W, 0), (0.7123, D, 0)]}
    for name, keys in stories.items():
        want = walk(m, 1000, keys, 1.0)
        for fps in FPS[:-1]:
            got = walk(m, fps, keys, 1.0, jitter=0.1)
            assert far(got, want) < 0.002, f"{name} at {fps} fps goes {got}, at 1000 {want}"
            how_far[name, fps] = far(walk(m, fps, keys, 1.0, enhanced=False, jitter=0.1), want)
    assert max(how_far.values()) > 0.05, "the original should depend on the frames"
    # as it is on paper: speeding up, walking, stopping
    keys = [(0.1031, W, 1), (0.6031, W, 0)]
    want = WALK * (0.5 - WALK / ACCEL / 2) + WALK * WALK / DECEL / 2
    for fps in FPS:
        got = walk(m, fps, keys, 1.0)
        assert abs(max(map(abs, got)) - want) < 0.002, f"{got} m instead of {want}"

    # wherever between two frames the key goes down
    rng = random.Random(8)
    ways = [walk(m, 60, [(t, W, 1), (t + 0.08, W, 0)], 0.6) for t in (rng.uniform(0.1, 0.12) for _ in range(12))]
    assert max(far(a, ways[0]) for a in ways) < 0.001, ways
    ways = [walk(m, 60, [(t, W, 1), (t + 0.08, W, 0)], 0.6, enhanced=False) for t in (rng.uniform(0.1, 0.12) for _ in range(12))]
    assert max(far(a, ways[0]) for a in ways) > 0.05

    # the speed isn't taken back when somebody else set it, and a steady one stays what it was
    p = Player(m, 60)
    p.press(0.01, W, 1)
    for _ in range(40):
        p.step()
    assert far(p.step(), p.step()) < 1e-6
    p.w.write(p.data + 0x400 + 0x148, bytes(12))
    v = p.step()
    assert 0 < max(map(abs, v)) < ACCEL / 60, f"it should start from the rest that it was brought to: {v}"
    # something else than the controller moves the pawn
    p = Player(m, 30)
    p.press(0.001, W, 1)
    step = p.m.call

    def scripted(va, args, ret):
        if va == p.m.recon.exports[SPEED]:
            p.w.write(p.listener + 0xFC, bytes(8))
        return step(va, args, ret)
    p.m.call = scripted
    try:
        assert max(map(abs, p.step())) == 0, "a blocked player moved"
    finally:
        del p.m.call
    # a sprint has its speed at once
    p = Player(m, 60)
    p.press(0.001, W, 1)
    for _ in range(30):
        p.step()
    now["sprint"] = 1
    p.w.write(p.listener + 0x158, b"\0\1")
    first = max(map(abs, p.step()))
    assert abs(first - max(map(abs, p.step()))) < 1e-5 and abs(first - SPRINT) < 1e-5, first


def sprints(call):
    m, apart = call.machine, []
    for start, end in ((0.4031, 0.7517), (0.4031, 0.4093), (0.4111, 0.6333)):
        keys = [(0.05, W, 1), (start, RUN, 1), (end, RUN, 0), (1.0, W, 0)]

        def run(fps, **how):
            return walk(m, fps, keys, 1.4, sprint=1, **how)
        want = run(1000)
        for fps in FPS[:-1]:
            got = run(fps, jitter=0.1)
            # a click that is over before the frame has seen it is a sprint of a frame
            assert far(got, want) < (0.004 if end - start > 1.1 / fps else 1.2 * (SPRINT - WALK) / fps), f"sprint from {start} to {end} at {fps} fps goes {got}, at 1000 {want}"
            apart.append(far(run(fps, enhanced=False, jitter=0.1), want))
    assert max(apart) > 0.04, apart


# --- P0159
UPDATE_CONTEXT = "?update@hkpCharacterContext@@QEAAXAEBUhkpCharacterInput@@AEAUhkpCharacterOutput@@@Z"
GRAVITY = 9.81


def jump(s, fps, height=1.0, start=(4.0, 0.0), enhanced=True, full=0, platform=0.0, wait=0.0, path=None):
    """One jump from flat ground, through the states that the character controller has, steered to the side: (highest point,
    way along, way to the side)"""
    m, w = s.m, s.w
    make = lambda name, size: m.call(m.vas[name][0], [w.alloc(bytes(size))], "ptr")  # noqa: E731
    ground, air = make("??0hkpCharacterStateOnGround@@QEAA@XZ", 0x20), make("??0hkpCharacterStateInAir@@QEAA@XZ", 0x40)
    vtable = bytearray(m.read(0x1826438F0, 0x60))
    slot = vtable.index(struct.pack("<Q", m.vas[AIR][0]))
    if enhanced:
        vtable[slot:slot + 8] = struct.pack("<Q", m.recon.exports[AIR])
    w.u64(ground, 0x182643CC0)
    w.u64(air, w.alloc(bytes(vtable)))
    leap = w.alloc(struct.pack("<QI4xf4x", 0x182643D00, 0x1FFFF, height))
    w.f32(air + 0x14, 4.0)
    w.f32(ground + 0x14, 4.0)
    w.f32(air + 0x20, platform)
    states = w.alloc(struct.pack("<QI4x3Q", 0, 0x1FFFF, ground, leap, air) + bytes(0x40))
    context = bytearray(0x60)
    struct.pack_into("<I", context, 8, 0x1FFFF)
    struct.pack_into("<fxxxxQ", context, 0x10, 1.0, states)
    struct.pack_into("<B3xfff", context, 0x44, 1, 625.0, 1000.0, 1.0)
    context, flags = w.alloc(bytes(context)), w.alloc(bytes(4) + bytes([full]) + bytes(11))
    if wait:
        w.write(s.ours("?g_jumpWait@@3UJumpWait@@A"), struct.pack("<Qf", air, wait))
    at, v, peak, out = [0.0] * 3, [*start, 0.0], 0.0, w.alloc(bytes(0x20))
    dt, before = 1 / fps, None
    for n in range(2 * fps):
        d = bytearray(0xD0)
        struct.pack_into("<2fB", d, 0, 1.0, 0.0, n == 0)
        struct.pack_into("<3f", d, 0x10, 0, 0, 1)
        struct.pack_into("<3f", d, 0x20, 1, 0, 0)
        struct.pack_into("<I", d, 0x40, 2 if n == 0 else 0)
        struct.pack_into("<3f", d, 0x50, 0, 0, 1)
        struct.pack_into("<2f", d, 0x88, dt, fps)
        struct.pack_into("<3f", d, 0xA0, *v)
        struct.pack_into("<3fxxxxQ", d, 0xB0, 0, 0, -GRAVITY, flags)
        m.call(m.vas[UPDATE_CONTEXT][0], [context, w.alloc(bytes(d)), out], "void")
        v = struct.unpack("<3f", m.read(out, 12))
        before, at = at, [p + s_ * dt for p, s_ in zip(at, v)]
        peak = max(peak, at[2])
        if path is not None:
            path.append(at[2])
        if at[2] <= 0:
            share = before[2] / (before[2] - at[2])  # where it lands, within the step
            return peak, *(a + (b - a) * share for a, b in zip(before[:2], at[:2]))
    raise AssertionError("it never lands")


def air(call):
    got = {}
    for fps in (60, 120, 144, 240, 400):
        for enhanced in (True, False):
            with Session(call) as s:
                got[fps, enhanced] = jump(s, fps, enhanced=enhanced)
        assert abs(got[fps, True][0] - 1) < 0.001, f"{fps} fps: a jump of 1 m reaches {got[fps, True][0]}"
        off = far(got[fps, True][1:], got[60, False][1:])
        assert off < 0.04, f"{fps} fps: {off} m off the original's jump at its own steps: {got}"
    assert far(got[240, False][1:], got[60, False][1:]) > 0.6, f"the original should depend on the step: {got}"
    # P0162: a key that goes down within a frame of 1/30 s, which has several steps
    speed = (2 * GRAVITY) ** 0.5
    for fps in (60, 144, 240):
        for wait in (0.0, 0.002, 0.009, 0.021, 0.032):
            path = []
            with Session(call) as s:
                peak, *_ = jump(s, fps, wait=wait, path=path)
            for n, z in enumerate(path):
                t = max(0.0, (n + 1) / fps - wait)
                assert abs(z - (speed * t - GRAVITY * t * t / 2)) < 0.0015, f"{fps} steps, {wait} s late: {z} m after {n + 1} steps"
            assert abs(peak - 1) < 0.002
    with Session(call) as s:  # a mode with full control stays that
        assert jump(s, 240, full=1) == jump(s, 240, full=1, enhanced=False)


# --- P0162: from the key to the state in the air
JUMP, JUMPS = "?ProcessJump@CPawnInputListener@@AEAAXXZ", 0xA7B30616
PAWN_MOVES = "?UpdateMovement@CPawn@@QEAAXAEBV?$ndVec_tpl@M$02@@AEBV?$ndAngle@M@@_N2@Z"
BODY_MOVES = "?SetMoveInput@CPhysRigidCharacterControllerEntityImpl@@UEAAXAEBUSPhysCharacterControllerEntityMoveInput@@@Z"


class Instead:
    """Other code for an original that ours calls: a stand-in by its name would be one for ours too. The first bytes, which only
    save registers, are where the jump to ours goes."""

    def __init__(self, m, name, *code):
        self.m, self.code = m, b"".join(code) + b"\xC3"
        self.at = m.vas[name][0] + (7 if name == BODY_MOVES else 5)  # whole instructions

    def put(self, code):
        self.m.mu.mem_write(self.at, code)
        self.m.mu.ctl_remove_cache(self.at - 7, self.at + len(code))

    def __enter__(self):
        self.was = self.m.read(self.at, len(self.code))
        self.put(self.code)

    def __exit__(self, *_):
        self.put(self.was)


def handed_over(call):
    m = call.machine
    for fps in (30, 144):
        p = Player(m, fps)
        ours, w = m.recon.exports, p.w
        w.u32(m.u64(p.control + 0x1B8) + 0x20 + 0x10, JUMPS)  # the key of the sprint jumps
        wait = lambda: struct.unpack("<Qf", m.read(ours["?g_jumpWait@@3UJumpWait@@A"], 12))  # noqa: E731
        p.press(0.2017, RUN, 1)
        pawn, other = m.u64(p.listener + 0x188), w.alloc(bytes(0x200))
        bodies = {}
        for who in (pawn, other):
            state_ = w.alloc(bytes(0x40))
            bodies[who] = (w.alloc(bytes(0xC0) + struct.pack("<Q", state_)), state_)

        def moves(who, jumps):  # both functions of one pawn, the second from within the first
            body, _ = bodies[who]
            move = w.alloc(bytes(0x18) + bytes([jumps]) + bytes(0x27))
            with Instead(m, BODY_MOVES), \
                    Instead(m, PAWN_MOVES, b"\x48\x83\xEC\x28\x48\xB9", struct.pack("<Q", body), b"\x48\xBA", struct.pack("<Q", move),
                            b"\x48\xB8", struct.pack("<Q", ours[BODY_MOVES]), b"\xFF\xD0\x48\x83\xC4\x28"):
                m.call(ours[PAWN_MOVES], [who, bytes(12), bytes(4), 0, 0], "void")

        def jump_key():  # the pawn is on the ground: it jumps
            with Instead(m, JUMP, b"\x48\xB8", struct.pack("<Q", p.data + 0x1E0 + 8), b"\x80\x08\x80"):
                m.call(ours[JUMP], [p.listener], "void")
        while p.time + 1 / fps < 0.2017:
            p.step()
        begin = p.time
        p.step()
        jump_key()
        moves(other, 1)
        assert wait()[0] == 0, "somebody else's jump begins with the frame"
        moves(pawn, 0)
        assert wait()[0] == 0, "no jump"
        moves(pawn, 1)
        at, seconds = wait()
        assert at == bodies[pawn][1] and abs(seconds - (0.2017 - begin)) < 1e-4, f"{fps} fps: {at:X} waits {seconds} s, not {0.2017 - begin}"
        moves(pawn, 0)
        assert wait()[0] == 0, "it is over in the next frame"
        p.step()
        moves(pawn, 1)
        assert wait()[0] == 0, "a jump without a key begins with the frame"
        # already jumping: nothing new
        jump_key()
        moves(pawn, 1)
        assert wait()[0] == 0


CASES = [{"name": n, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": handed_over} for n in (JUMP, PAWN_MOVES, BODY_MOVES)]
CASES += [{"name": SPEED, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": exact},
         {"name": SPEED, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": sprints},
         {"name": AIR, "ret": "void", "check": air}]
