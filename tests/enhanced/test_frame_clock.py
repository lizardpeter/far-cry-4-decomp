"""P0030, P0031"""
import random
import struct

import test_engineservices_timer as faithful
from session import Session
from test_engineservices_timer import SLEEP, VAR

UPDATE, UNLOCK, SYNCED = "?Update@CTimer@@QEAAXXZ", "?UnlockFrameRate@CTimer@@QEAAXXZ", "?SetSyncedGameTime@CTimer@@QEAAXM@Z"
ELAPSED = "?IsElapsed@CBudgetTimer@@QEBA_NXZ"
PACE = "?SynchMainToTargetNextGpuFrame@CEnginePipelineTiming@@QEAAXXZ"
HZ = 10_000_000


class Windows:
    """The performance counter, which moves on by `step` ticks each time it is read, and a waitable timer that wakes up
    to `resolution` seconds late."""
    now, step, resolution, high, waits = 0, 5, 0.0005, True, 0
    frequency = HZ
    rng = random.Random(3)

    def qpc(self, r):
        r.write(r.arg(0), struct.pack("<q", self.now))
        self.now += self.step
        return 1

    def qpf(self, r):
        r.write(r.arg(0), struct.pack("<q", self.frequency))
        return 1

    def create(self, r):
        return 0 if r.arg(2) & 2 and not self.high else 0x77

    def set(self, r):
        due = struct.unpack("<q", r.read(r.arg(1), 8))[0]
        assert r.arg(0) == 0x77 and due < 0
        self.due = self.now - due * self.frequency // 10_000_000
        return 1

    def wait(self, r):
        assert r.arg(0) == 0x77
        tick = int(self.resolution * self.frequency)
        self.now = max(self.now, self.due) + (self.rng.randrange(tick) if self.high else -self.due % tick)
        self.waits += 1
        return 0

    def reset(self, seconds=0.0, step=5, resolution=0.0005, high=True):
        self.now, self.step, self.resolution, self.high, self.waits = round(seconds * HZ), step, resolution, high, 0


win = Windows()
IMPORTS = {"QueryPerformanceCounter": win.qpc, "QueryPerformanceFrequency": win.qpf, "CreateWaitableTimerExW": win.create,
           "SetWaitableTimer": win.set, "WaitForSingleObject": win.wait,
           "GetTickCount": lambda r: win.now * 1000 // HZ, "fmodf": faithful.CASES[6]["imports"]["fmodf"]}


def sleep(r):
    win.now += max(r.arg(0) & 0xFFFFFFFF, 1) * HZ // 1000
    return 0


def start(s, seconds=0.0, focus=1, **k):
    """A CTimer whose last frame was now"""
    win.now = round(seconds * HZ)
    s.w.write(s.w.va(VAR), struct.pack("<qqd", 0, 0, 1 / HZ))
    s.w.u8(s.w.va("g_hasFocus"), focus)
    last = seconds if "last" not in k else k.pop("last")
    va = faithful.timer(s.w, last=last, **k)
    s.w.write(s.w.va(faithful.PERIOD), struct.pack("<d", 1 / HZ))
    return va


def clock(call):
    # 240 fps after 0, 4, 30 and 1,000 hours: every frame time within 1 microsecond, the sum exact
    for hours in (0, 4, 30, 1000):
        with Session(call) as s:
            win.reset(step=1)
            t = start(s, hours * 3600.0)
            begin, total = win.now, 0.0
            for i in range(240):
                win.now = begin + round((i + 1) * HZ / 240)
                s.run(UPDATE, [t])
                dt = s.f64(t + 0x48)
                assert abs(dt - 1 / 240) < 1e-6, f"after {hours} h a frame of 1/240 s is measured as {dt}"
                total += dt
            assert abs(total - 1.0) < 1e-6 and abs(s.f64(t + 0x38) - 1.0) < 1e-6, f"after {hours} h a second is {total}"
    with Session(call) as s:
        win.reset(step=1)
        t = start(s, 4 * 3600.0)
        worst, begin = 0.0, win.now
        for i in range(48):
            win.now = begin + round((i + 1) * HZ / 240)
            s.run(UPDATE, [t], original=True)
            worst = max(worst, abs(s.f64(t + 0x48) - 1 / 240))
        assert worst > 2e-4, "the original should be off by a large part of a frame after 4 hours"
    # 5,000 fps after 8 hours: the original sleeps until its clock moves, 2 ms
    with Session(call) as s:
        win.reset(step=1)
        t = start(s, 8 * 3600.0)
        for i in range(50):
            win.now += HZ // 5000
            s.run(UPDATE, [t])
            assert not s.m.calls and 1.9e-4 < s.f64(t + 0x48) < 2.1e-4, "it should not sleep"


def like_original(call):
    """Clamp, catch-up, pause and slow motion, at a time that the original's float clock still has exactly"""
    for dt in (1, 2, 3, 6, 7, 64, 700):  # of 1/64 s
        for k in (dict(), dict(paused=1), dict(cheat=1), dict(slowmo=0.25), dict(catchup=1, acc=0.5), dict(catchup=1, acc=9.99),
                  dict(catchup=1, acc=0.5, locked=1), dict(maxdt=0.05), dict(maxdt=0.05, catchup=1), dict(cur=7.0, synced=2.0)):
            after = []
            for original in (True, False):
                with Session(call) as s:
                    win.reset(step=0)
                    t = start(s, 64.0, **k)
                    s.w.write(s.w.va(VAR), struct.pack("<qqd", 0, 0, 1 / HZ))
                    win.now += dt * HZ // 64
                    s.run(UPDATE, [t], original=original)
                    after.append(s.m.read(t, 0xB0))
            fields = [struct.unpack("<8xII16xd8x5d2B6xdd?7xd?3xII12x3d", a) for a in after]
            assert all(abs(x - y) < 1e-6 for x, y in zip(*fields)), f"{dt}/64 s, {k}: {fields[0]} and {fields[1]}"


def loading_budget(call):
    """The budget that CWorld::Update started has the same time left after a wait: here 5 ms, and a frame starts every 1/30 s"""
    with Session(call) as s:
        win.reset(step=1)
        s.setting("max_fps", 30)
        t = start(s, 5.0)
        budget, watch = s.w.alloc(bytes(0xF0)), s.w.alloc(bytes(0x10))
        enabled = s.w.alloc(b"\1")
        s.w.write(budget + 8, struct.pack("<Q", watch))
        s.w.write(budget + 0x38, struct.pack("<f", 0.005))
        s.w.write(budget + 0x48, struct.pack("<QI", enabled, 1))
        s.w.u64(s.w.va("?ms_instance@CBudgetTimer@@1PEAV1@EA"), budget)
        for i in range(4):
            win.now += HZ // 1000  # 1 ms of loading
            s.w.write(watch, struct.pack("<Qf", win.now - HZ // 1000, 0.005))
            before = win.now
            s.run(UPDATE, [t])
            assert not i or win.now - before > HZ // 50, "it should have waited"
            used = win.now - struct.unpack("<Q", s.m.read(watch, 8))[0]
            assert abs(used - HZ // 1000) < 20, f"{used / HZ * 1000:.2f} ms of the budget are used, not 1"
            assert not s.run(ELAPSED, [budget], "bool", original=True) & 1, "nothing would be loaded in this frame"


def cadence(call):
    for fps, frames, high in ((30, 30, True), (60, 60, True), (144, 144, True), (480, 160, True), (1000, 250, True),
                              (999, 111, True), (60, 20, False), (144, 24, False)):
        with Session(call) as s:
            win.reset(step=20 if high else 60, resolution=0.0005 if high else 0.015625, high=high)
            s.setting("max_fps", fps)
            t = start(s, 5.0)
            s.run(UPDATE, [t])  # the first: no cadence yet
            first = win.now
            for i in range(1, frames + 1):
                win.now += int(win.rng.uniform(0.1, 0.8) * HZ / fps)  # the frame's work
                s.run(UPDATE, [t])
                due = first + i * HZ / fps
                assert abs(win.now - due) <= 3 * win.step, f"{fps} fps: frame {i} starts {(win.now - due) / HZ * 1e6:.1f} us off"
                assert abs(s.f64(t + 0x48) - 1 / fps) < 1.8e-5, f"{fps} fps: a frame time of {s.f64(t + 0x48)}"
            assert win.waits or fps > 900 or not high, f"{fps} fps: it never slept"
    # 10,000,000 ticks a second aren't a multiple of 144 or 997: a second of frames is still a second, to 0.3 us.
    for fps in (144, 997):
        with Session(call) as s:
            win.reset(step=1)
            s.setting("max_fps", fps)
            t = start(s, 5.0)
            s.run(UPDATE, [t])
            first = win.now
            for i in range(1, fps + 1):
                win.now += HZ // fps - 50  # nearly the whole frame, so that the spin is short
                s.run(UPDATE, [t])
            assert abs(win.now - first - HZ) <= 3, f"{fps} fps: {fps} frames take {(win.now - first) / HZ} s"
    # A frame that takes three times as long begins a new cadence at once, and the ones after it have their full time.
    with Session(call) as s:
        win.reset(step=20)
        s.setting("max_fps", 100)
        t = start(s, 5.0)
        s.run(UPDATE, [t])
        win.now += 3 * HZ // 100
        before = win.now
        s.run(UPDATE, [t])
        assert win.now - before < 200, "a late frame should start at once"
        s.run(UPDATE, [t])
        assert abs(s.f64(t + 0x48) - 0.01) < 1.2e-5, "the frame after a late one should have its full time"
    # In the background, and without any limit
    for focus, limit, background, expect in ((0, 0, 30, 1 / 30), (0, 20, 30, 1 / 20), (1, 0, 30, 0), (0, 0, 0, 0), (0, 144, 0, 1 / 144)):
        with Session(call) as s:
            win.reset(step=20)
            s.setting("max_fps", limit)
            s.setting("max_fps_unfocused", background)
            t = start(s, 5.0, focus=focus)
            for _ in range(3):
                s.run(UPDATE, [t])
            assert abs(s.f64(t + 0x48) - expect) < 2e-5, f"focus {focus}, limits {limit} and {background}: {s.f64(t + 0x48)}"


def update(call):
    like_original(call)
    clock(call)
    cadence(call)
    loading_budget(call)


def pipeline(call, engine, render, frames=240, original=False):
    """An engine thread and a render thread that takes over at the end of each frame. Seconds of an engine frame and of a
    render frame are given by functions. Returns (frames a second, average age of the input at the hand-over), after a
    second's start."""
    with Session(call) as s:
        win.reset(step=20)
        t = start(s, 5.0)
        timing = s.w.alloc(0xC8)
        s.w.write(s.w.va(faithful.PERIOD), struct.pack("<d", 1 / HZ))
        free, ages, times = win.now, [], []
        last = win.now
        gpu = [0.0] * 30
        for i in range(frames):
            if not original:
                s.run(UPDATE, [t])
            sampled = win.now
            win.now += int(engine(i) * HZ)
            wait = max(free - win.now, 0)
            win.now += wait
            ages.append(win.now - sampled)
            times.append(win.now)
            work = render(i)
            free = win.now + int(work * HZ)
            # m_lastMain, as PreStartRenderThread leaves it; m_lastRender and m_averageGpuFrameTime for the original
            s.w.write(timing + 0xC, struct.pack("<fff", (win.now - last) / HZ, wait / HZ, 0.0))
            gpu = gpu[1:] + [work]
            s.w.write(timing + 0x24, struct.pack("<fff", work, 0.0, 0.0))
            s.w.f32(timing + 0xA8, sum(gpu) / 30)
            last = win.now
            s.run(PACE, [timing], original=original)
        half = frames // 2
        return (frames - half - 1) * HZ / (times[-1] - times[half]), sum(ages[half:]) / (frames - half) / HZ


def pacing(call):
    rng = random.Random(5)
    noise = [rng.uniform(0.9, 1.1) for _ in range(1000)]
    for engine, render in ((0.003, 0.010), (0.002, 0.005), (0.001, 0.0069), (0.0008, 0.002)):
        fps, age = pipeline(call, lambda i: engine * noise[i], lambda i: render)
        assert fps > 0.995 / render, f"{engine * 1e3} and {render * 1e3} ms: the render thread gets only {fps:.1f} fps"
        assert age < engine + 0.0008 + 0.11 * render, f"{engine * 1e3} and {render * 1e3} ms: input {age * 1e3:.2f} ms old"
    # With the engine thread the slower one there is nothing to wait for.
    fps, age = pipeline(call, lambda i: 0.004, lambda i: 0.002)
    assert fps > 249 and age < 0.0041, f"{fps:.1f} fps, input {age * 1e3:.2f} ms old"
    # A sudden load on the engine thread costs one frame at most.
    fps, _ = pipeline(call, lambda i: 0.006 if i > 180 else 0.002, lambda i: 0.008)
    assert fps > 124, f"{fps:.1f} fps after the load changed"
    # The original sleeps, by whole milliseconds and the system's tick
    with Session(call) as s:
        win.reset()
        timing = s.w.alloc(struct.pack("<9f", 0, 0, 0, 0.010, 0, 0, 0, 0, 0) + struct.pack("<3f", 0.016, 0, 0) + bytes(0xC8 - 48))
        s.w.write(s.w.va(faithful.PERIOD), struct.pack("<d", 1 / HZ))
        s.run(PACE, [timing], original=True)
        assert [c for c in s.m.calls if c[0] == SLEEP], "the original should sleep"
        s.run(PACE, [timing])
        assert not s.m.calls and not win.waits, "ours should not"


def exact_base(name, *args):
    def check(call):
        for hours in (0, 9):
            with Session(call) as s:
                win.reset(step=1)
                t = start(s, hours * 3600.0 + 0.0123456)
                s.run(name, [t, *args])
                win.now += HZ // 1000
                s.run(UPDATE, [t])
                assert abs(s.f64(t + 0x48) - 0.001) < 2e-6, f"after {hours} h the next frame has {s.f64(t + 0x48)}"
    return check


FAKES = {SLEEP: sleep}
OBSERVE = {SLEEP: 1}
CASES = [
    {"name": UPDATE, "ret": "void", "imports": IMPORTS, "fakes": FAKES, "observe": OBSERVE, "check": update},
    {"name": UNLOCK, "ret": "void", "imports": IMPORTS, "check": exact_base(UNLOCK)},
    {"name": SYNCED, "ret": "void", "imports": IMPORTS, "check": exact_base(SYNCED, ("f", 100.5))},
    {"name": PACE, "ret": "void", "imports": IMPORTS, "fakes": FAKES, "observe": OBSERVE, "check": pacing},
]
