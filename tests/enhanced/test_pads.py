"""P0117: which slots are asked for a pad, and when. P0164: when in a frame a pad or a mouse button changed"""
import random
import struct

import test_engine_inputcontroller as controller
import test_hid_xinput as pads
import test_raw_input as raw
from harness import World
from session import Session

UPDATE = pads.sym("Update", "UEAAXMPEAVEventHandler@2@@Z")
FREQUENCY = 10_000_000
clock = [0]


def counter(r):
    r.write(r.arg(0), struct.pack("<q", clock[0]))
    return 1


def frequency(r):
    r.write(r.arg(0), struct.pack("<q", FREQUENCY))
    return 1


def slot(m, i, connected, buttons=0):
    m.write(pads.PADS + 0x40 * i, bytes([connected, connected]) + bytes(6) + pads.pad(buttons) + pads.caps())


class Game:
    def __init__(self, s, there=()):
        s.m.reset()
        self.s, w = s, s.w
        clock[0] = 1000
        manager = pads.manager(w)
        w.u8(manager + 0x117, 1)
        w.u64(w.va("?ms_instance@InputManager@HID@@1PEAV12@EA"), manager)
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(0xB0)))
        self.driver = pads.driver(w, [pads.info((pads.pad(), pads.pad()), connected=0) for _ in range(4)])
        for i in range(4):
            slot(s.m, i, i in there)

    def frame(self, seconds):
        """The slots that were asked"""
        clock[0] += int(seconds * FREQUENCY)
        self.s.run(UPDATE, [self.driver, ("f", seconds), 0])
        return [c[1] for c in self.s.m.calls if c[0] == "XInputGetState"]

    def connected(self):
        return [self.s.m.read(self.driver + 0xA0 + 0x54 * i + 0x50, 1)[0] for i in range(4)]


def check(call):
    with Session(call) as s:
        g = Game(s, there=(1,))
        first = g.frame(0.001)
        assert sorted(first) == [0, 1, 2, 3], f"all are looked at at first, not {first} {s.m.calls}"
        assert g.connected() == [0, 1, 0, 0]
        asked = [g.frame(0.001) for _ in range(2000)]
        assert all(1 in a for a in asked), "the pad that is there is read in every frame"
        others = [i for a in asked for i in a if i != 1]
        assert len(others) <= 9 and set(others) == {0, 2, 3} and max(map(len, asked)) <= 2, f"empty slots in 2 s: {others}"
        # one is plugged in, used, and taken away with a button held
        slot(s.m, 3, 1)
        frames = 0
        while not g.connected()[3]:
            g.frame(0.01)
            frames += 1
            assert frames <= 101, "a new pad isn't seen within a second"
        slot(s.m, 3, 1, buttons=0x1000)
        g.frame(0.01)
        assert s.m.read(g.driver + 0xA0 + 4 * 0x54 + 4, 4) == b"\3\0\0\0", "the pad that is used isn't the current one"
        slot(s.m, 3, 0)
        g.frame(0.01)
        assert g.connected() == [0, 1, 0, 0]
        for _ in range(3):
            g.frame(0.01)
            assert not s.run(pads.sym("HasThereBeenAnyKeyInput", "UEAA_NXZ"), [g.driver], "bool", original=True), "a button of a pad that is gone"
        # slow frames don't look at more of them
        assert max(len(g.frame(3.0)) for _ in range(8)) == 2


def with_timer(setup):
    def scene(w):
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), w.alloc(bytes(0xB0)))
        return setup(w)
    return scene


def answering(seed):
    """Every slot has a pad, or the game isn't in front; the first frame looks at all slots."""
    rng = random.Random(seed)
    return pads.update([(1, rng.random() < 0.8, rng.choice((pads.pad(), pads.pad(1), pads.pad(lx=9000)))) for _ in range(4)],
                       [pads.info((pads.pad(rng.randrange(9)), pads.pad(rng.randrange(9))), idle=rng.random(), index=rng.randrange(2),
                                  connected=rng.random() < 0.7, on=rng.randrange(2)) for _ in range(4)], rng.randrange(4), rng.random() < 0.8)


# --- P0164
CONTROLLER = "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z"
STICK, MOUSE = pads.sym("GetInputValue", "AEAAMKEW4FrameIndex@InputDriver@2@@Z"), \
    "?GetInputValue@DirectInputMouse@HID@@UEAAMEW4FrameIndex@InputDriver@2@@Z"
MOVE, SHOOT, RELOAD = 0xEF3E3778, 0xA56E9BB9, 0x1234
RIGHT_TRIGGER, STICK_X, STICK_Y, LEFT = 15, 16, 17, 1
controls = {}
MOMENT_FAKES = {**pads.FAKES, **(raw.CASES[0].get("fakes") or {}), **controller.FAKES,
                "?GetControl@InputMapper@HID@@QEBAPEAVAbstractInput@Controls@2@K@Z": lambda r: controls[r.arg(1) & 0xFF]}
MOMENT_IMPORTS = {**raw.IMPORTS, **controller.IMPORTS, "QueryPerformanceFrequency": frequency}


class Moments(raw.Game):
    """A pad in slot 0, as its own thread sees it, and a mouse, through their devices to the times of the signals"""

    def __init__(self, m, fps):
        m.use(MOMENT_FAKES, None, MOMENT_IMPORTS)
        m.reset()
        super().__init__(World(m))
        w = self.w
        w.write(m.vas["s_timerVar"][0], struct.pack("<qqd", 0, 0, 1 / FREQUENCY))
        manager = pads.manager(w)
        w.u8(manager + 0x117, 1)
        w.u64(w.va("?ms_instance@InputManager@HID@@1PEAV12@EA"), manager)
        self.driver = pads.driver(w, [pads.info((pads.pad(), pads.pad()), connected=0) for _ in range(4)])
        self.device("Mouse")
        assert self.acquire()

        def control(name, *args):  # an AbstractInput whose GetControlValue asks the device
            load = (b"\x48\xB9", b"\x48\xBA", b"\x49\xB8", b"\x49\xB9")
            body = b"\x48\x83\xEC\x28" + b"".join(o + struct.pack("<Q", a) for o, a in zip(load, args)) + \
                b"\x48\xB8" + struct.pack("<Q", m.recon.exports[name]) + b"\xFF\xD0\x48\x83\xC4\x28\xC3"
            at = w.alloc(body)
            m.mu.ctl_remove_cache(at, at + len(body))
            return w.alloc(struct.pack("<Q", w.alloc(bytes(0x48) + struct.pack("<Q", at))))
        controls.clear()
        controls.update({0: control(STICK, self.driver, 0, STICK_Y, 0), 1: control(STICK, self.driver, 0, STICK_X, 0),
                         2: control(STICK, self.driver, 0, RIGHT_TRIGGER, 0), 3: control(MOUSE, self.obj, 0, 0, 0),
                         4: control(STICK, self.driver, 0, 0, 0)})
        of = controller
        self.control = of.scene([of.binding(of.PAIR, 0, 1, dead=(0.2, 1.0, 0.0))],
                                [of.binding(of.SINGLE, 2, dead=(0.1, 1.0, 0.0)), of.binding(of.SINGLE, 3)])(w)[0]
        blocs = m.u64(self.control + 0x1B8)
        for i, signal in enumerate((MOVE, SHOOT)):
            w.u32(blocs + 0x20 * i + 0x10, signal)
        self.fps, self.time, self.events, self.n, self.frames = fps, 0.0, [], 0, 0
        self.state = {}
        self.slot()

    def slot(self):
        self.w.write(pads.PADS, b"\1\1" + bytes(6) + pads.pad(packet=self.n, **self.state) + pads.caps())

    def ask(self, signal, change):
        out = self.w.alloc(4)
        if self.ours("?GetSignalShare@@YA_NIW4SignalChange@@AEAM@Z", [signal, change, out], "bool"):
            return self.time + (struct.unpack("<f", self.m.read(out, 4))[0] - 1) / self.fps

    def step(self):
        m, w = self.m, self.w
        end = self.time + 1 / self.fps
        while self.events and self.events[0][0] <= end:
            t, what = self.events.pop(0)
            raw.state["clock"] = round(t * FREQUENCY) - 1
            if isinstance(what, int):
                self.input(raw.moved(buttons=what))
            else:
                self.n += 1
                self.state = what
                self.slot()
                self.ours("?Look@PadThread@@YAXH@Z", [0], "void")
        self.time = end
        raw.state["clock"] = round(end * FREQUENCY)
        self.frames += 1
        w.u32(self.timer + 8, self.frames)
        w.write(self.timer + 0x48, struct.pack("<dd", 1 / self.fps, 1 / self.fps))
        w.write(m.recon.exports["s_frameEnd"], struct.pack("<d", end))
        w.write(m.recon.exports["s_frameLength"], struct.pack("<d", 1 / self.fps))
        self.ours(UPDATE, [self.driver, ("f", 1 / self.fps), 0], "void")
        w.u32(self.timer + 8, self.frames - 1)  # which this counts up again
        self.frame()
        self.ours(CONTROLLER, [self.control, 0, 1], "void")
        at = m.recon.exports["?g_moveInput@@3UMoveInput@@A"]
        _, count, *sent = struct.unpack("<IIff", m.read(at, 16))
        if not count:
            return None
        got = [struct.unpack("<3f", m.read(at + 16 + 12 * i, 12)) for i in range(count)]
        assert got[-1][1:] == tuple(sent), f"the frame's own state is the last one: {got} {sent}"
        return got + [(1.0, 0, 0)]


def moments(call):
    m = call.machine
    full, half = 32767, round(32767 * 0.6)  # half: 0.5 behind the dead zone
    for fps in (30, 60, 144):
        g = Moments(m, fps)
        for _ in range(5):
            g.step()
        times = [0.3017, 0.3123, 0.4511, 0.4567, 0.5003]
        g.events = list(zip(times, [dict(ly=half), dict(ly=full), dict(ly=full, rt=20), dict(ly=full, rt=200), dict()])) + \
            [(0.6013, LEFT), (0.6129, 2 * LEFT)]
        way, value, downs, ups = 0.0, 0.0, [], []
        while g.time < 0.8:
            got = g.step()
            for a, b in zip(got or [], (got or [])[1:]):
                way += (b[0] - a[0]) / fps * a[1]
                value = a[1]
            if got is None:
                way += value / fps
            downs += [t for t in [g.ask(SHOOT, 2)] if t]
            ups += [t for t in [g.ask(SHOOT, 1)] if t]
        want = 0.5 * (times[1] - times[0]) + times[4] - times[1]
        assert abs(way - want) < 1e-4, f"the stick at {fps} fps: {way} s forward, not {want}"
        for got, want in ((downs, (times[3], 0.6013)), (ups, (times[4], 0.6129))):
            assert len(got) == 2 and all(abs(a - b) < 1e-4 for a, b in zip(got, want)), f"{fps} fps: {got}, not {want}"
        assert g.ask(RELOAD, 0) is None


faithful = next(c for c in pads.CASES if c["name"] == UPDATE)
CASES = [{**faithful, "imports": {**faithful["imports"], "QueryPerformanceCounter": counter, "QueryPerformanceFrequency": frequency,
                                  "CreateThread": lambda r: 7, "CloseHandle": lambda r: 1},
          "same": [with_timer(answering(i)) for i in range(60)], "check": check},
         {"name": UPDATE, "ret": "void", "fakes": MOMENT_FAKES, "imports": MOMENT_IMPORTS, "check": moments},
         {"name": MOUSE, "ret": "float", "fakes": MOMENT_FAKES, "imports": MOMENT_IMPORTS, "check": moments}]
