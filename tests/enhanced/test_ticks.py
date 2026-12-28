"""P0167 to P0170: updates of a fixed length, whatever the frame rate, and what is drawn between them.

The scene is the game's own: InitializeGraphicsDatabase with all its lists, and CSceneObjectManager's hand-over to the renderer.
"""
import math
import random
import struct

import test_frame_clock as clock
import test_raw_input as raw
from harness import World
from session import Session
from test_frame_clock import HZ, win
from test_raw_input import BREAK, key, moved

RUN, UPDATE = "?Run@CXGame@@QEAA_NAEA_N@Z", clock.UPDATE
TICK = 1 / 120
FPS = (24, 30, 60, 97, 120, 144, 240, 500, 1000)


# --- the clock
class Ticks:
    def __init__(self, s, rate=120, **k):
        self.s, self.due = s, s.w.alloc(4)
        s.setting("tick_rate", rate)
        win.reset(step=0)
        self.t = clock.start(s, 10.0, **k)

    def show(self):
        """The frame is handed over to be drawn."""
        self.s.run("?Show@Ticks@@YAXXZ", [])
        self.s.run("?HandOver@Ticks@@YAXXZ", [])

    def frame(self, now):
        """(the lengths of the updates, where the last one ended, the place between them that is drawn)"""
        s = self.s
        win.now = round(now * HZ)
        on = s.run("?BeginFrame@Ticks@@YA_NAEAH@Z", [self.due], "bool")
        lengths = []
        for _ in range(struct.unpack("<i", s.m.read(self.due, 4))[0]):
            if on:
                s.run("?Begin@Ticks@@YAXXZ", [])
            s.run(UPDATE, [self.t])
            if on:
                s.run("?End@Ticks@@YAXXZ", [])
            lengths.append(s.f64(self.t + 0x48))
        return lengths, s.f64(self.t + 0x20), s.run("?GetBlend@Ticks@@YAMXZ", [], "float")


def ticking(call):
    rng = random.Random(6)
    for fps in FPS:
        with Session(call) as s:
            g, now, count = Ticks(s), 10.0, 0
            while now < 11.0:
                now += rng.uniform(0.8, 1.2) / fps
                lengths, end, share = g.frame(now)
                assert all(x == TICK for x in lengths), f"{fps} fps: {lengths}"
                count += len(lengths)
                assert abs(end - (10 + count * TICK)) < 1e-9 and -1e-6 < now - end < TICK + 1e-6, f"{fps} fps: at {now} the ticks are at {end}"
                assert abs(share - (now - end) / TICK) < 1e-3
            assert abs(count - (now - 10) * 120) < 1.01, f"{fps} fps: {count} ticks in {now - 10} s"
            assert abs(s.f64(g.t + 0x38) - count * TICK) < 1e-9
    with Session(call) as s:
        g = Ticks(s)
        # a stall: a tenth of a second goes on, the rest is left out
        lengths, end, share = g.frame(15.0)
        assert len(lengths) == 12 and abs(end - 15.0) < TICK and share < 1.001
        assert len(g.frame(15.0 + 1.5 * TICK)[0]) == 1
        # a pause: one update a frame, as long as it is
        s.w.u8(g.t + 0x58, 1)
        lengths = [g.frame(16.0 + i / 97)[0] for i in range(1, 4)]
        assert all(len(x) == 1 for x in lengths) and abs(lengths[1][0] - 1 / 97) < 1e-6, lengths
        s.w.u8(g.t + 0x58, 0)
        lengths = [n for i in range(4, 100) for n in g.frame(16.0 + i / 97)[0]]
        assert set(lengths) == {TICK} and abs(len(lengths) - 96 / 97 * 120) < 1.01
    with Session(call) as s:  # slow motion: as many ticks, each worth less
        g = Ticks(s, slowmo=0.25)
        assert g.frame(10.0 + 3.5 * TICK)[0] == [TICK / 4] * 3
    with Session(call) as s:  # catching up, in cinematics: nothing is left out
        g = Ticks(s, catchup=1)
        counts = [len(g.frame(10.5 + i / 60)[0]) for i in range(20)]
        assert max(counts) == 12 and sum(counts) == int((0.5 + 19 / 60) * 120 + 1e-6), counts
    with Session(call) as s:  # switched off
        g = Ticks(s, rate=0)
        lengths = [g.frame(10.0 + i / 97)[0] for i in range(1, 5)]
        assert all(len(x) == 1 and abs(x[0] - 1 / 97) < 1e-6 for x in lengths), lengths


# --- the input, each tick with what had happened by its end
def input_of_ticks(call):
    with Session(call) as s:
        s.m.reset()
        g = raw.Game(s.w)
        far = 1 << 62
        see = lambda t: g.ours("?SeeUntil@RawInput@@YAXJ@Z", [t], "void")  # noqa: E731
        see = lambda t: g.ours("?SeeUntil@RawInput@@YAX_J@Z", [t], "void")  # noqa: E731, F811
        down = lambda code: g.ours("?GetSeenChanges@RawInput@@YAII@Z", [code], "u32") & 1  # noqa: E731
        motion = lambda: g.motion("?GetSeenMotion@RawInput@@YA?AUMotion@1@XZ")[:2]  # noqa: E731
        see(0)
        story, x = [], 0
        rng = random.Random(9)
        at = 1000
        for i in range(600):
            at += rng.randrange(1, 400)
            raw.state["clock"] = at - 1
            if i % 3:
                x += 1
                g.input(moved(x=1))
                story.append((at, x, None, None))
            else:
                code, on = 0x11 + i % 4, rng.random() < 0.5
                g.input(key(code, 0 if on else BREAK))
                story.append((at, x, code, on))
        held = {}
        n = 0
        for t in range(0, at + 5000, 777):
            see(t)
            while n < len(story) and story[n][0] <= t:
                _, x, code, on = story[n]
                if code is not None:
                    held[code] = on
                n += 1
            seen = story[n - 1][1] if n else 0
            assert motion()[0] == seen, f"at {t}: {motion()} of {seen} counts"
            assert all(down(c) == int(v) for c, v in held.items()), f"at {t}: {held}"
        see((1 << 63) - 1)
        assert motion()[0] == story[-1][1] and far


# --- the scene
BIG = 0x3_0000_0000


class Scene:
    """The game's lists of scene objects. One tick writes to the originals, a frame hands them over, the renderer reads the copies."""

    def __init__(self, m):
        if hasattr(m, "ticks_memory"):
            m.mu.mem_unmap(BIG, 0x2000_0000)
        m.mu.mem_map(BIG, 0x2000_0000)  # zeros
        m.ticks_memory = BIG
        m.reset()
        self.m, self.w = m, World(m)
        for name in list(m.vas):
            if name.startswith("??__E?ms_typeInfo@C") and "CSceneObjectTypeInfo" in name:
                m.call(m.vas[name][0], [], "void")
        m.call(m.vas["?InitializeGraphicsDatabase@@YAX_N@Z"][0], [1], "void")
        self.manager = m.u64(m.vas["?ms_instance@CSceneObjectManager@@1PEAV1@EA"][0])

    def list(self, kind):
        return self.m.vas[f"?ms_typeInfo@{kind}@@2V?$CSceneObjectTypeInfo@V{kind}@@@@A"][0] + 0x30

    def do(self, what, kind, args, ret):
        tail = {"CreateObject": f"QEAA?AV?$CSceneObjectHandle@V{kind}@@@@_N@Z", "DestroyObject": f"QEAAXV?$CSceneObjectHandle@V{kind}@@@@@Z",
                "ModifyOriginal": f"QEAAAEAV{kind}@@AEBV?$CSceneObjectHandle@V{kind}@@@@_N@Z"}[what]
        return self.m.call(self.m.vas[f"?{what}@?$CSceneObjectContainer@V{kind}@@@@{tail}"][0], [self.list(kind), *args], ret)

    def create(self, kind):
        handle = self.w.alloc(8)
        self.do("CreateObject", kind, [handle, 1], "void")
        return handle

    def destroy(self, kind, handle):
        self.do("DestroyObject", kind, [struct.unpack("<I", self.m.read(handle, 4))[0]], "void")

    def modify(self, kind, handle):
        return self.do("ModifyOriginal", kind, [handle, 1], "u64")

    def read(self, kind, handle, side=0x18):  # the renderer's; 0x10: the game's
        index = struct.unpack("<I", self.m.read(handle, 4))[0] & 0xFFFFFF
        return self.m.u64(self.m.u64(self.m.u64(self.list(kind) + side)) + 8 * index)

    def ours(self, name, args=(), ret="void"):
        return self.m.call(self.m.recon.exports[name], list(args), ret)

    def tick(self, write):
        self.ours("?Restore@Blend@@YAXXZ")
        write()
        self.ours("?EndTick@Blend@@YAXXZ")

    def frame(self, share):
        self.ours("?Show@Blend@@YAXM@Z", [("f", share)])
        for name in ("Synchronize", "PrepareUpdate"):
            self.m.call(self.m.vas[f"?{name}@CSceneObjectManager@@QEAAXXZ"][0], [self.manager], "void")
            if name == "Synchronize":
                yield

    def f32(self, va, n):
        return struct.unpack(f"<{n}f", self.m.read(va, 4 * n))


def big(r):
    if r.arg(0) and r.arg(0) != 0x99:
        return r.arg(0)
    m = r.m
    va = m.ticks_memory
    size = r.arg(1) if not r.arg(0) else r.arg(2)
    m.ticks_memory += size + 0xFFFF & ~0xFFFF if not r.arg(0) else size + 15 & ~15
    assert m.ticks_memory < BIG + 0x2000_0000, "out of memory"
    return va


def system(r):
    r.write(r.arg(0), struct.pack("<IIQQQIIIHH", 9, 4096, 0x10000, 0x7FFFFFFF0000, 1, 1, 0, 0x10000, 0, 0))
    return 0


SCENE = {"VirtualAlloc": big, "VirtualFree": lambda r: 1, "GetSystemInfo": system, "GetTickCount": lambda r: 1,
         "GetCurrentThreadId": lambda r: 1, "GetProcessHeap": lambda r: 0x99, "HeapAlloc": big, "HeapFree": lambda r: 1,
         "sqrtf": lambda r: ("f", math.sqrt(r.f32(0))), "sinf": lambda r: ("f", math.sin(r.f32(0))),
         "cosf": lambda r: ("f", math.cos(r.f32(0))), "atan2f": lambda r: ("f", math.atan2(r.f32(0), r.f32(1))),
         "asinf": lambda r: ("f", math.asin(max(-1.0, min(1.0, r.f32(0))))),
         "acosf": lambda r: ("f", math.acos(max(-1.0, min(1.0, r.f32(0)))))}
T, B, C = "CSceneTransform", "CSceneSkeleton", "CSceneCamera"


def matrix(t, speed=8.0, turn=4.0, size=1.5):
    a = turn * t
    c, s = math.cos(a) * size, math.sin(a) * size
    return struct.pack("<16f", c, s, 0, 0, -s, c, 0, 0, 0, 0, size, 0, 100 + speed * t, 200 - speed * t, 5, 1)


def view(t):
    """Position, front, up and right of a camera that turns, looks up and leans over more and more."""
    yaw, pitch, roll = -3.0 * t, 0.3, 0.2 + 0.5 * t
    sy, cy, sp, cp = math.sin(yaw), math.cos(yaw), math.sin(pitch), math.cos(pitch)
    front, up, right = (-sy * cp, cy * cp, sp), (sy * sp, -cy * sp, cp), (cy, sy, 0.0)
    lean = [math.cos(roll) * a + math.sin(roll) * b for a, b in zip(right, up)]
    return (5 * t, 0.0, 2.0), front, [math.cos(roll) * b - math.sin(roll) * a for a, b in zip(right, up)], lean


def near(a, b, within):
    return max(abs(x - y) for x, y in zip(a, b)) <= within


def drawn(call):
    m = call.machine
    m.use({"atexit": lambda r: 0}, None, SCENE)
    s = Scene(m)
    s.w.write(m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], m.read(m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], 64))
    car, still, bones, camera = s.create(T), s.create(T), s.create(B), s.create(C)
    grow = lambda va: m.call(m.vas["?SetBoneCount@CSceneSkeleton@@QEAAXI@Z"][0], [va, 3], "void")  # noqa: E731

    def write(n, with_car=True):
        def fn():
            t = n * TICK
            if with_car:
                m.write(s.modify(T, car) + 0x10, matrix(t) + bytes(12))
            va = s.modify(B, bones)
            grow(va)
            m.write(m.u64(va + 8), b"".join(matrix(t + i, speed=1.0) for i in range(3)))
            va = s.modify(C, camera)
            m.write(va + 0x14, struct.pack("<6f", *[1.0 + 0.1 * t] * 6))
            place, front, up, right = view(t)
            m.write(va + 0x54, struct.pack("<18f", *place, 0, 0, 0, *front, *up, *right, 0, 0, math.remainder(3.1 + 3.0 * t, 2 * math.pi)))
        return fn
    m.write(s.modify(T, still) + 0x10, matrix(0) + bytes(12))
    write(0)()
    s.ours("?EndTick@Blend@@YAXXZ")
    for _ in s.frame(0.0):
        pass
    before = m.read(s.read(T, still) + 0x10, 76)

    # frames of any rate: the renderer has the place at the time that is a tick behind
    rng, now, n = random.Random(3), 0.0, 0
    for frame in range(160):
        now += rng.choice((0.2, 0.45, 1.0, 1.3, 2.6)) * TICK
        while (n + 1) * TICK <= now:
            n += 1
            s.tick(write(n))
            assert m.read(s.read(T, car, 0x10) + 0x10, 64) == matrix(n * TICK), "the game reads its own values"
        if n < 1:
            continue
        share = now / TICK - n
        t = (n - 1 + share) * TICK
        for _ in s.frame(share):
            got = s.f32(s.read(T, car) + 0x10, 16)
            assert near(got, struct.unpack("<16f", matrix(t)), 2e-3), f"frame {frame}, {share}: {got[12:]} instead of {matrix(t)[48:]}"
            skin = s.f32(m.u64(s.read(B, bones) + 8), 48)
            assert near(skin, struct.unpack("<48f", b"".join(matrix(t + i, speed=1.0) for i in range(3))), 2e-3)
            eye = s.f32(s.read(C, camera) + 0x54, 18)
            place, front, up, right = view(t)
            assert near(eye[:3], place, 1e-4) and near(eye[6:15], (*front, *up, *right), 1e-4), f"{eye}"
            assert abs(math.remainder(eye[17] - 3.1 - 3.0 * t, 2 * math.pi)) < 1e-4, "the angle takes the short way round"
            assert near(s.f32(s.read(C, camera) + 0x14, 1), (1.0 + 0.1 * t,), 1e-5)
            assert m.read(s.read(T, still) + 0x10, 76) == before, "what doesn't move is left alone"

    # it stops: a tick later the renderer has just its place, and nothing more is written to it
    n += 1
    s.tick(write(n, False))
    for _ in s.frame(0.3):
        assert m.read(s.read(T, car) + 0x10, 64) == matrix((n - 1) * TICK)
    n += 1
    s.tick(write(n, False))
    for _ in s.frame(0.3):
        assert m.read(s.read(T, car) + 0x10, 64) == matrix((n - 1) * TICK - TICK)
    index = struct.unpack("<I", m.read(car, 4))[0] & 0xFFFFFF
    slot = m.u64(s.list(T) + 0x48) + 16 * index
    s.tick(lambda: None)
    for _ in s.frame(0.3):
        pass
    assert m.read(slot + 11, 1)[0] & 1, "an object at rest is written to"

    # it is put somewhere else: at once, not through the walls in between
    s.tick(lambda: m.write(s.modify(T, car) + 0x10, matrix(50.0)))
    for _ in s.frame(0.4):
        assert m.read(s.read(T, car) + 0x10, 64) == matrix(50.0)
    # several ticks in one frame: between the last two
    for i in range(1, 6):
        s.tick(lambda i=i: m.write(s.modify(T, car) + 0x10, matrix(50.0 + i * TICK)))
    for _ in s.frame(0.5):
        assert near(s.f32(s.read(T, car) + 0x10, 16), struct.unpack("<16f", matrix(50 + 4.5 * TICK)), 2e-3)
    # no tick, another frame: it goes on from the ticks, not from what was shown
    for _ in s.frame(0.9):
        assert near(s.f32(s.read(T, car) + 0x10, 16), struct.unpack("<16f", matrix(50 + 4.9 * TICK)), 2e-3)
    # destroyed while it moves, and another in its place
    other = []

    def replace():
        s.destroy(T, car)
    s.tick(replace)
    for _ in s.frame(0.5):
        pass

    def born():
        other.append(s.create(T))
        m.write(s.modify(T, other[0]) + 0x10, matrix(9.0))
    s.tick(born)
    for _ in s.frame(0.5):
        assert m.read(s.read(T, other[0]) + 0x10, 64) == matrix(9.0), "a new object doesn't come from the old one's place"
    s.tick(lambda: m.write(s.modify(T, other[0]) + 0x10, matrix(9.0 + TICK)))
    for _ in s.frame(0.5):
        assert near(s.f32(s.read(T, other[0]) + 0x10, 16), struct.unpack("<16f", matrix(9 + TICK / 2)), 2e-3), "its first step is one"
    # a pause: everything is the game's again
    s.ours("?Forget@Blend@@YAXXZ")
    assert m.read(s.read(T, other[0], 0x10) + 0x10, 64) == matrix(9.0 + TICK)


def aimed(call):
    """The drawn view is where the newest mouse counts put it, at any place between two ticks, and stands between their places."""
    m = call.machine
    late = "@@YA?AULatchCounts@@XZ"
    counts, turn = {}, [0, 0, 9, 9, 9, 9]

    def give(which):
        def fake(r):
            r.write(r.arg(0), struct.pack("<2q", *counts[which]))
            return r.arg(0)
        return fake

    def per_count(r):
        r.write(r.arg(1), struct.pack("<6f", *turn))
        return 1
    ours = m.recon.exports
    m.use({"atexit": lambda r: 0, ours["?LatchCountsSoFar" + late]: give("now"), ours["?LatchCountsTaken" + late]: give("taken"),
           ours["?LatchTurnPerCount@@YA_NAEAVCPawn@@AEAULatchTurn@@@Z"]: per_count}, None, SCENE)
    s = Scene(m)
    from settings_of import configure
    configure(s.w, tick_rate=120, late_latch=1)

    m.write(ours["?s_areOn@Ticks@@3_NA"], b"\1")
    camera, rng = s.create(C), random.Random(12)
    YAW, PITCH, ROOM = -1.7e-4, -1.7e-4, 1.2
    axes = lambda yaw, pitch: ((-math.sin(yaw) * math.cos(pitch), math.cos(yaw) * math.cos(pitch), math.sin(pitch)),  # noqa: E731
                               (math.sin(yaw) * math.sin(pitch), -math.cos(yaw) * math.sin(pitch), math.cos(pitch)))

    def tick(n, at):
        def write():
            yaw, pitch = 0.4 + at[0] * YAW, max(-ROOM, min(ROOM, at[1] * PITCH))
            va = s.modify(C, camera)
            front, up = axes(yaw, pitch)
            side = (math.cos(yaw), math.sin(yaw), 0.0)
            m.write(va + 0x54, struct.pack("<18f", 0.03 * n, 0, 2, 0, 0, 0, *front, *up, *side, pitch, 0, yaw))
            turn[:] = [YAW, PITCH, 9, 9, ROOM - pitch, ROOM + pitch]
            counts["taken"] = at
            s.ours("?LateLatchNote@@YAXAEBVCSceneCamera@@AEBV?$ndVec_tpl@M$02@@AEAVCPawn@@@Z", [va, struct.pack("<3f", *side), 0])
        s.ours("?Restore@Blend@@YAXXZ")
        write()
        s.ours("?LateLatchEndTick@@YAXXZ")
        s.ours("?EndTick@Blend@@YAXXZ")
    history, x, y = [], 4_000_000_000, 0
    x0 = x
    for n in range(60):
        history.append((x - x0, y))
        at = (x - x0, y)
        tick(n, at)
        for _ in range(rng.randrange(3)):  # frames until the next one
            x += rng.randrange(-900, 900)
            y += rng.randrange(-700, 700)
            share, counts["now"] = rng.random(), (x - x0, y)
            s.ours("?Show@Blend@@YAXM@Z", [("f", share)])
            s.ours("?Synchronize@CSceneObjectManager@@QEAAXXZ", [s.manager])
            seen = s.read(C, camera)
            front, up = s.w.alloc(12), s.w.alloc(12)
            turned = s.ours("?LateLatchTurn@@YA_NAEBVCSceneCamera@@AEAV?$ndVec_tpl@M$02@@1@Z", [seen, front, up], "bool")
            m.call(m.vas["?PrepareUpdate@CSceneObjectManager@@QEAAXXZ"][0], [s.manager], "void")
            if n < 1:
                continue
            assert turned, "the view isn't the player's any more"
            want = axes(0.4 + (x - x0) * YAW, max(-ROOM, min(ROOM, y * PITCH)))
            if abs(history[-1][1] * PITCH) < ROOM and abs(history[-2][1] * PITCH) < ROOM:
                assert near(s.f32(front, 3), want[0], 2e-5) and near(s.f32(up, 3), want[1], 2e-5), \
                    f"tick {n}, {share}: {s.f32(front, 3)} {s.f32(up, 3)}, by the mouse {want}"
            place = s.f32(seen + 0x54, 1)[0]
            assert abs(place - 0.03 * (n - 1 + share)) < 1e-5, f"tick {n}, {share}: at {place}, turned from {history[-2]} to {history[-1]}"


# --- the loop
def loop(call):
    """Which steps a frame is made of, by their functions, with the scheduler replaced by a list"""
    m = call.machine
    frames, steps = [], []
    names = {v[0]: n for n, v in m.vas.items() if "@CXGame@@" in n or "@CEngine@@" in n}
    game = {}

    left = [0, 99]  # ticks of this frame that are still to come, and those until the game is to quit

    def resume(r):
        if left[0]:
            left[0] -= 1
            left[1] -= 1
            return int(left[1] > 0)
        if not frames:
            return 0
        due, has = frames.pop(0)
        m.write(m.recon.exports["s_frame"], struct.pack("<iB", due, has))
        left[0] = max(due - 1, 0)
        return 1

    def step(r):
        _, function = struct.unpack("<QQ", r.read(r.arg(1), 16))
        ours = {m.recon.exports[k]: k for k in m.recon.exports if "FrameSteps" in k}
        name = ours.get(function) or names.get(function) or names.get(m.canon(function)) or hex(function)
        steps.append((name.split("@")[0][1:], r.arg(2) & 0xFF))
        return 0
    fakes = {"?CheckResumeUpdate@CXGame@@QEAA_NXZ": resume,
             "?ShearsExec@@YAXAEAVLTSync@Shears@Gear@@V?$CSimpleCallback@$$A6AXXZ@@W4TaskType@Nomad@@@Z": step,
             "?InsertSync@LTSync@Shears@Gear@@QEAAXXZ": lambda r: steps.append("|") or 0}
    fakes = {next(n for n in m.vas if n.split("@")[0] == k.split("@")[0] and all(p in n for p in k.split("@")[1:2])): v for k, v in fakes.items()}
    wait = next(n for n in m.vas if n.startswith("?WaitTasksDone@LTSync@"))
    fakes[wait] = lambda r: steps.append("done") or 0
    m.use(fakes, None, {})
    m.reset()
    w = World(m)
    game = w.alloc(bytes(0x200))
    w.u64(w.va("?ms_instance@CGame@@1PEAV1@EA"), game)
    w.u64(w.va("?ms_instance@CEngine@@1PEAV1@EA"), game)
    frames += [(1, 0), (0, 1), (3, 1)]
    m.call(m.recon.exports[RUN], [game, w.alloc(8)], "bool")
    got = " ".join(x if isinstance(x, str) else x[0] + (f":{x[1]}" if x[1] else "") for x in steps)
    update = ("PreUpdateEngine | UpdateEngPrePhys_Step1 | UpdateEngPrePhys_Entity | UpdateEngPrePhys_Step2 | UpdateEngPhys:2 UpdateEngAI:3 | "
              "UpdateEngPostPhys_Step1 | UpdateEngPostPhys_Entity | UpdateEngPostPhys_Step2 | PostUpdateEngine |")
    begin, end = "Begin | SimpleProcessMessages | done", "Render | PostRenderEngine | done"
    tick = f"BeginTick | {update} EndTick | done"
    want = " ".join([begin, update, "done", end, begin, "Show |", end, begin, tick, tick, tick, "Show |", end])
    assert got == want, f"{got}\n instead of\n{want}"
    # told to quit in the second of five ticks: no third
    steps.clear()
    frames.append((5, 1))
    left[:] = [0, 2]
    m.call(m.recon.exports[RUN], [game, w.alloc(8)], "bool")
    assert sum(x[0] == "BeginTick" for x in steps if x != "|" and x != "done") == 2, steps


# --- what counts drawn frames
DISSOLVE = "?BeginFrame@LodTransition@@YAXXZ"
SEEN = "?GetVisibilityInfo@CDuniaSimulationRenderData@@UEAAXAEA_NAEAMAEAV?$Vector3@M@Gear@@@Z"
BLUR = ("?CreateParametersProvider_Apply@CPostFxMotionBlurRenderer@@SAPEAVIShaderParameterProvider@@AEBUSPostFxParameters@@"
        "AEBVCScenePostFxMotionBlur@@PEAVCIndirectTexture@@2@Z")


def dissolving(call):
    """A model dissolves in 0.8 s, in 0.4 s when many do, at any frame rate, with ticks and without."""
    rng = random.Random(8)
    for rate, load, wanted in ((120, 0, 0.8), (0, 0, 0.8), (120, 500, 0.4), (120, 437, 0.8 - 0.124 * 1.6)):
        for fps in (3, 24, 60, 144, 500):
            if not rate and fps == 3:
                continue  # the clock's limit of 0.1 s
            with Session(call) as s:
                g, now, sums, sixteenths = Ticks(s, rate=rate, maxdt=1.0), 10.0, 0.0, 0
                context, rest = s.w.va("?g_executionContext@LodTransition@@3UCExecutionContext@1@A"), \
                    s.w.va("?s_remainder@?1??InitFrameStep@SSimpleInstance@LodTransition@@SAKM@Z@4MA")
                counts = s.w.alloc(0x4020)
                s.w.u64(context, counts)
                s.m.write(rest, bytes(4))
                start = None
                while now < 14.0:
                    now += rng.uniform(0.8, 1.2) / fps
                    lengths, end, share = g.frame(now)
                    g.show()
                    shown = end - (1 - share) * TICK if rate else end
                    start = shown if start is None else start
                    s.w.u32(counts + 0x4018, load)
                    s.run(DISSOLVE, [])
                    if shown > start:
                        step, first, second = struct.unpack("<fII", s.m.read(context + 8, 12))
                        sums, sixteenths = sums + step, sixteenths + first + second
                    assert s.m.read(counts + 0x4018, 8) == bytes(8), "the original has counted anew"
                want = (shown - start) / wanted
                assert abs(sums - want) < 0.02 * want, f"tick rate {rate}, {fps} fps: {sums} transitions in {shown - start} s, not {want}"
                assert abs(sixteenths / 16 - 1.1 * want) < 0.02 * want + 0.13, f"{fps} fps: {sixteenths / 16} instead of {1.1 * want}"


def seen(call):
    """A tree is in view through all the ticks up to the second frame that doesn't draw it."""
    for rate in (120, 0):
        for fps in (15, 40, 60, 120, 300):
            with Session(call) as s:
                m, w = s.m, s.w
                g = Ticks(s, rate=rate)
                last, tree = w.alloc(32), w.alloc(0x140)
                w.u64(w.va("?ms_typeInfo@CRealtreeRenderData@@2V?$CSceneObjectTypeInfo@VCRealtreeRenderData@@@@A") + 0x40,
                      w.alloc(struct.pack("<Q", w.alloc(struct.pack("<QQ", 0, w.alloc(bytes(24) + struct.pack("<Q", last)))))))
                w.u32(tree + 0x130, 0x7000001)
                out = w.alloc(64)
                now, asked = 10.0, []

                def ask():
                    m.write(out, b"\x07")
                    s.run(SEEN, [tree, out, out + 16, out + 32])
                    return m.read(out, 1)[0]
                since, original = 99, s.run
                wrong = []

                def run(name, args, ret="void"):
                    result = original(name, args, ret)
                    if name == UPDATE:
                        asked.append(1)
                        # frames that share a tick can't be told apart, so it may be in view for that much longer
                        shared = -(-fps // 120) if rate and fps >= 120 else 0
                        got = ask()
                        if frame > 3 and (got != 1 if since <= 2 else got != 0 and since > 2 + shared):
                            wrong.append((frame, since))
                    return result
                s.run = run
                for frame in range(40):
                    now += 1 / fps
                    since += 1
                    g.frame(now)
                    g.show()
                    if frame % 7 in (0, 1, 3):
                        m.write(last, struct.pack("<i4f", struct.unpack("<i", m.read(g.t + 8, 4))[0], 9.0, 1.0, 2.0, 3.0))
                        since = 0
                s.run = original
                assert asked and not wrong, f"tick rate {rate}, {fps} fps: (frame, frames since it was drawn) {wrong[:5]}"
                assert struct.unpack("<f", m.read(out + 16, 4))[0] == 3.0 and struct.unpack("<3f", m.read(out + 32, 12)) == (1.0, 2.0, 3.0)
                m.write(last, bytes(4))
                assert ask() == 7, "never drawn: left as it is"


def blurred(call):
    for rate in (120, 0):
        with Session(call) as s:
            m, w = s.m, s.w
            provider = w.alloc(struct.pack("<f", 7.0) * 0x100)
            m.use({**s.fakes, m.u64(m.recon.exports["__imp_original$" + BLUR]): lambda r: provider} if hasattr(s, "fakes") else
                  {m.u64(m.recon.exports["__imp_original$" + BLUR]): lambda r: provider}, None, clock.IMPORTS)
            g = Ticks(s, rate=rate)
            shown = None
            for i in range(1, 30):
                lengths, end, share = g.frame(10 + i / 37)
                g.show()
                at_, shown = shown, end - (1 - share) * TICK
                assert s.run(BLUR, [1, 2, 3, 4], "ptr") == provider
                told = s.f32(provider + 0x210)
                if not rate:
                    assert told == 7.0, "the original's own"
                elif at_ is not None:
                    assert abs(told - (shown - at_)) < 1e-6 and abs(told - 1 / 37) < 1e-3
            assert m.read(provider, 0x210) == struct.pack("<f", 7.0) * 0x84


CASES = [{"name": UPDATE, "ret": "void", "imports": clock.IMPORTS, "check": ticking},
         {"name": UPDATE, "ret": "void", "imports": raw.IMPORTS, "check": input_of_ticks},
         {"name": RUN, "ret": "bool", "check": drawn}, {"name": RUN, "ret": "bool", "check": aimed}, {"name": RUN, "ret": "bool", "check": loop},
         {"name": DISSOLVE, "ret": "void", "imports": clock.IMPORTS, "check": dissolving},
         {"name": SEEN, "ret": "void", "imports": clock.IMPORTS, "check": seen},
         {"name": BLUR, "ret": "ptr", "imports": clock.IMPORTS, "check": blurred}]
