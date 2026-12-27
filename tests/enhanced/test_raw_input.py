"""P0020 to P0023: enhanced/input/raw_input.cpp, and the mouse, keyboard and driver on top of it.

The raw input thread's own code runs here, on messages and RAWINPUT blocks made up below. What Windows itself does is
tested by tests/enhanced/native.
"""
import random
import struct

import test_hid_directinput as faithful
import test_hid_inputmanager as manager
import test_hid_xinput as xinput
from test_hid_directinput import base, cursor, device_com, keyboard, mouse, sym, window

MOUSE, KEYBOARD, RESYNC, REMOVED = "mouse", "keyboard", "resync", "removed"
BREAK, E0, E1 = 1, 2, 4
DEFAULTS = {"held": set(), "messages": [], "buffer": [], "focus": 1, "foreground": 0, "swap": 0, "registers": 1,
                "log": [], "overlay": 0, "chunk": 1000, "registered": [], "calls": [], "clock": 0}
state = {}


def block(kind, body, device=1):
    return struct.pack("<IIQQ", kind, 24 + len(body), device, 0) + body


def moved(x=0, y=0, buttons=0, data=0, flags=0, device=1):
    return block(0, struct.pack("<HxxHHIiiI", flags, buttons, data & 0xFFFF, 0, x, y, 0), device)


def key(code, flags=0, vkey=0x41, device=2):
    return block(1, struct.pack("<HHHHII", code, flags, 0, vkey, 0, 0), device)


def turned(delta):
    return moved(buttons=0x400, data=delta)


# --- Windows
def get_message(r):
    if not state["messages"]:
        return 0  # ends the thread, which Windows never does
    kind, *rest = state["messages"].pop(0)
    message, w, l = {"input": (0xFF, 0, 0x77), MOUSE: (0x8000, 0, 0), KEYBOARD: (0x8000, 1, 0), RESYNC: (0x8001, 0, 0),
                     REMOVED: (0xFE, 2, 0)}[kind]
    if kind == "input":
        state["buffer"] = list(rest[0])
        state["focus"] = rest[1]
    r.write(r.arg(0), struct.pack("<QIxxxxQq", 0x5000, message, w, l) + bytes(16))
    return 1


def raw_data(r):
    assert (r.arg(0), r.arg(1), r.arg(4) & 0xFFFFFFFF) == (0x77, 0x10000003, 24)
    data = state["buffer"].pop(0)
    r.write(r.arg(2), data)
    return len(data)


def raw_buffer(r):
    size = struct.unpack("<I", r.read(r.arg(1), 4))[0]
    out, n = b"", 0
    while state["buffer"] and n < state["chunk"]:
        b = state["buffer"][0]
        if len(out) + (len(b) + 7 & ~7) > size:
            break
        out += state["buffer"].pop(0).ljust(len(b) + 7 & ~7, b"\xEE")
        n += 1
    if out:
        r.write(r.arg(0), out)
    return n


def register(r):
    page, usage, flags, target = struct.unpack("<HHIQ", r.read(r.arg(0), 16))
    assert page == 1 and target == 0x5000 and r.arg(1) & 0xFFFFFFFF == 1 and r.arg(2) & 0xFFFFFFFF == 16
    state["registered"].append((usage, flags))
    return state["registers"]


def owner(r):
    r.write(r.arg(1), struct.pack("<I", 42 if state["focus"] else 43))
    return 1


def clock(r):
    state["clock"] += 1
    r.write(r.arg(0), struct.pack("<q", state["clock"]))
    return 1


def log(r):
    state["log"].append(r.read(r.arg(1), (r.arg(2) & 0xFFFFFFFF)))
    return 1


def note(name, result=1):
    def fn(r):
        state["calls"].append(name)
        return result
    return fn


METRICS = {0: 1920, 1: 1080, 78: 3840, 79: 2160}
IMPORTS = {**faithful.IMPORTS,
           "GetMessageA": get_message, "GetRawInputData": raw_data, "GetRawInputBuffer": raw_buffer,
           "RegisterRawInputDevices": register, "GetWindowThreadProcessId": owner, "GetCurrentProcessId": lambda r: 42,
           "QueryPerformanceCounter": clock, "GetForegroundWindow": lambda r: state["foreground"],
           "GetAsyncKeyState": lambda r: 0x8000 if r.arg(0) & 0xFF in state["held"] else 1,
           "MapVirtualKeyA": lambda r: {0x41: 0x1E, 0xA3: 0xE01D}.get(r.arg(0) & 0xFFFFFFFF, 0),
           "GetSystemMetrics": lambda r: state["swap"] if r.arg(0) & 0xFF == 23 else METRICS[r.arg(0) & 0xFF],
           "GetModuleHandleW": lambda r: state["overlay"], "GetLastError": lambda r: 87, "WriteFile": log,
           "CreateWindowExA": note("window", 0x5000), "DefWindowProcA": note("free", 0), "SetEvent": note("SetEvent"),
           "PostMessageA": note("post"), "CreateThread": note("CreateThread", 7), "CreateEventA": lambda r: 9,
           "SetThreadPriority": note("priority"), "GetCurrentThread": lambda r: 0, "CloseHandle": lambda r: 1,
           "WaitForSingleObject": note("wait", 0)}


class Game:
    """The thread and the game's functions, over the memory of one call."""

    def __init__(self, w, registered=True, **settings):
        state.clear()
        state.update({k: v.copy() if hasattr(v, "copy") else v for k, v in DEFAULTS.items()}, **settings)
        self.w, self.m = w, w.m
        self.window = window(w)
        state["foreground"] = self.window
        cursor(w, 300, 300)
        self.timer = w.alloc(bytes(0xB0))
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), self.timer)
        w.u64(w.m.recon.exports["g_log"], 0x70)  # as if the log file were open
        if registered:
            self.thread((MOUSE,), (KEYBOARD,))

    def ours(self, name, args, ret):
        return self.m.call(self.m.recon.exports[name], args, ret)

    def thread(self, *messages):
        state["messages"] = list(messages)
        self.ours("?Thread@RawInput@@YAKPEAX@Z", [0], "u32")
        assert not state["buffer"], "raw input left unread"

    def input(self, *blocks, focus=1):
        self.thread(("input", blocks, focus))

    def motion(self, name="?GetMotion@RawInput@@YA?AUMotion@1@XZ"):
        out = self.w.alloc(bytes(32))
        self.ours(name, [out], "void")
        return struct.unpack("<qqq?", self.w.read(out, 25))

    def counts(self):
        return self.motion()[:2]

    def game_motion(self):
        return self.motion("?GetGameMotion@RawInput@@YA?AUGameMotion@1@XZ")

    def wheel(self):
        v = self.ours("?GetWheel@RawInput@@YA_JXZ", [], "u64")
        return v - (1 << 64) if v >> 63 else v

    def changes(self, code):
        return self.ours("?GetChanges@RawInput@@YAII@Z", [code], "u32")

    def events(self):
        out, all_ = self.w.alloc(bytes(40)), []
        for i in range(self.ours("?GetEventCount@RawInput@@YA_JXZ", [], "u64")):
            if self.ours("?GetEvent@RawInput@@YA_N_JAEAUEvent@1@@Z", [i, out], "bool"):
                all_.append((i, *struct.unpack("<qH?xi", self.w.read(out, 16))))
        return all_

    # a HID::DirectInputMouse or Keyboard
    def device(self, kind, **kw):
        self.kind = kind
        self.com = device_com(self.w)
        self.obj = (mouse if kind == "Mouse" else keyboard)(self.w, self.com, acquired=0, **kw)
        return self

    def method(self, name, tail, args, ret):
        return self.ours(sym(self.kind, name, tail), [self.obj, *args], ret)

    def acquire(self, take=1, win=None):
        return self.method("Acquire", "UEAA_NPEAUHWND__@@_N@Z", [self.window if win is None else win, take], "bool")

    def frame(self):
        """DirectInputDevice::Update: the state of the new frame"""
        self.w.u32(self.timer + 8, struct.unpack("<I", self.w.read(self.timer + 8, 4))[0] + 1)
        size = 20 if self.kind == "Mouse" else 256
        i = struct.unpack("<I", self.w.read(self.obj + 0x830, 4))[0] ^ 1
        assert self.method("UpdateDeviceState", "EEAAJK@Z", [i], "u32") == 0
        self.w.u32(self.obj + 0x830, i)
        return self.w.read(self.obj + 0x840 + size * i, size)

    def value(self, index, frame=0):
        name = "?GetInputValue@DirectInput%s@HID@@UEAAMEW4FrameIndex@InputDriver@2@@Z" % self.kind
        va = self.m.recon.exports.get(name) or self.m.vas[name][0]
        return struct.unpack("<f", struct.pack("<I", self.m.call(va, [self.obj, index, frame], "float")))[0]

    def acquired(self):
        return self.w.read(self.obj + 0x83E, 1)[0]


def axes(s):
    return struct.unpack_from("<iii", s)


def buttons(s):
    return [i for i in range(8) if s[12 + i] & 0x80]


def totals_story(g):
    """An event knows where the mouse was, to the report, in a run that is read at once."""
    x, y = g.counts()
    first = g.ours("?GetEventCount@RawInput@@YA_JXZ", [], "u64")
    game = lambda: g.ours("?SetGameMotion@RawInput@@YAXAEBUGameMotion@1@@Z", [struct.pack("<3qB7x", 0, 0, 0, 1)], "void")  # noqa: E731
    game()
    g.input(moved(10, -3), moved(5, 1, buttons=1), moved(100, 100), key(0x20), moved(-7, 0, buttons=2), key(0x20, 1), turned(120), moved(1, 1))
    out, at = g.w.alloc(bytes(40)), []
    for i in range(first, first + 5):
        assert g.ours("?GetEvent@RawInput@@YA_N_JAEAUEvent@1@@Z", [i, out], "bool")
        at.append(tuple(a - b for a, b in zip(struct.unpack("<qq", g.w.read(out + 16, 16)), (x, y))))
    assert at == [(15, -2), (115, 98), (108, 98), (108, 98), (108, 98)], at
    start = lambda: g.ours("?GetFirstEventOfFrame@RawInput@@YA_JXZ", [], "u64")  # noqa: E731
    game()
    assert start() == first, "the events of this frame"
    game()
    assert start() == first + 5, "none is new"


def thread_story(w):
    g = Game(w)
    assert [f for _, f in state["registered"]] == [0x2100, 0x2300] and [u for u, _ in state["registered"]] == [2, 6]
    rng = random.Random(5)
    # any number of reports, in runs of any length, from several mice: every count arrives
    want = [0, 0]
    for chunk in (1, 7, 1000):
        state["chunk"] = chunk
        run = [moved(rng.randrange(-40000, 40000), rng.randrange(-3, 4), device=rng.randrange(1, 5)) for _ in range(400)]
        for b in run:
            want[0] += struct.unpack_from("<i", b, 36)[0]
            want[1] += struct.unpack_from("<i", b, 40)[0]
        g.input(*run)
        assert g.counts() == tuple(want), f"{g.counts()} counts instead of {want}"
    g.input(*[moved(0x7FFFFFFF, -0x80000000)] * 5)
    assert g.counts() == (want[0] + 5 * 0x7FFFFFFF, want[1] - 5 * 0x80000000), "sums past 32 bits"
    before = g.motion()
    g.input(moved(5, 5), key(0x1E), turned(120), moved(buttons=1), focus=0)
    assert g.motion() == before and not g.wheel() and not g.changes(0x1E) and not g.changes(0x100), "input without focus"

    # keys and buttons, in order, with rising times
    g.input(moved(1, 0), key(0x11), key(0x11), moved(buttons=1), key(0x11, BREAK), moved(3, 0, buttons=2), turned(-120))
    assert [e[2:] for e in g.events()] == [(0x11, True, 0), (0x100, True, 0), (0x11, False, 0), (0x100, False, 0),
                                           (0x105, False, -120)], g.events()
    times = [e[1] for e in g.events()]
    assert times == sorted(times) and times[0] > before[2] and g.wheel() == -120
    assert (g.changes(0x11), g.changes(0x100)) == (2, 2)
    # the codes
    for b, code in [(key(0x1D, E0), 0x9D), (key(0x1D), 0x1D), (key(0x1C, E0), 0x9C), (key(0x36), 0x36),
                    (key(0x1D, E1, 0x13), 0xC5), (key(0x46, E0, 3), 0xC5), (key(0x37, E0, 0x2C), 0xB7),
                    (key(0x54, 0, 0x2C), 0xB7), (key(0x45, 0, 0x90), 0x45), (key(0, 0, 0x41), 0x1E),
                    (key(0, 0, 0xA3), 0x9D), (moved(buttons=4), 0x101), (moved(buttons=0x10), 0x102),
                    (moved(buttons=0x40), 0x103), (moved(buttons=0x100), 0x104)]:
        n = g.changes(code)
        g.input(b)
        assert g.changes(code) == n + 1, f"{code:X}"
        state["held"] = set(range(256))
        g.thread((REMOVED,))
        assert g.changes(code) == n + 2, "an unplugged device leaves its keys down"
    state["held"] = set()
    count = len(g.events())
    for b in (key(0x2A, E0, 0xFF), key(0x45, 0, 0xFF), key(0xFF), key(0, 0, 0x99), key(0x45, E1), key(0x99)):
        g.input(b)
    assert len(g.events()) == count, "a made-up key counts"
    # a release that was missed, and one that came while another program was in front
    g.input(key(0x11, vkey=0x57), key(0x12, vkey=0x45), key(0x13, vkey=0x52))
    g.input(key(0x13, BREAK), focus=0)
    assert g.changes(0x13) & 1 == 0, "a release without focus"
    state["held"] = {0x45}
    g.thread((RESYNC,))
    assert [g.changes(c) & 1 for c in (0x11, 0x12, 0x13)] == [0, 1, 0]
    # positions instead of movement: differences in pixels, for each device; the first is only a start
    before = g.counts()
    g.input(moved(0x8000, 0x8000, flags=1, device=9), moved(0, 0xFFFF, flags=3, device=10))
    assert g.counts() == before
    g.input(moved(0x8000 + 350, 0x8000, flags=1, device=9), moved(7, 0, device=1), moved(0x8000, 0xFFFF, flags=3, device=10))
    assert g.counts() == (before[0] + (0x8000 + 350) * 1920 // 65536 - 960 + 7 + 1920, before[1]), "positions"
    x = g.counts()[0]
    g.input(moved(0, 0, flags=1, device=11), moved(0xFFFF, 0, flags=1, device=11))
    assert g.counts()[0] == x + 1919, "from edge to edge"
    pixel = lambda i: (0x8000 + 350 + 13 * i) * 1920 // 65536
    start = g.counts()[0]
    for i in range(1, 200):
        g.input(moved(0x8000 + 350 + 13 * i, 0x8000, flags=1, device=9), focus=int(i != 100))
    assert g.counts()[0] - start == pixel(199) - pixel(0) - (pixel(100) - pixel(99)), "small steps are rounded away"
    # the queue keeps the newest
    for i in range(700):
        g.input(key(0x20), key(0x20, BREAK))
    events = g.events()
    total = events[-1][0] + 1
    assert total > 1400 and [e[0] for e in events] == list(range(total - 1023, total)), (total, len(events))
    totals_story(g)


def mouse_story(w):
    g = Game(w).device("Mouse", exclusive=0)
    g.input(moved(500, 500))
    assert not g.acquire(take=0) and not g.acquire(win=0)
    state["foreground"] = 0x1234
    assert not g.acquire(), "the mouse of another program"
    state["foreground"] = g.window
    assert not g.game_motion()[3]
    g.m.calls.clear()
    assert g.acquire() and g.acquire() and g.acquired()
    assert not [c for c in g.m.calls if c[0] in ("Acquire", "SetCooperativeLevel", "GetDeviceState")], "DirectInput holds it"
    assert axes(g.frame()) == (0, 0, 0), "counts from before it was acquired"
    g.input(moved(3, -4), moved(1, 0))
    assert g.game_motion() == (*g.game_motion()[:3], True) and g.counts()[0] - g.game_motion()[0] == 4
    assert axes(g.frame()) == (4, -4, 0) and g.value(8) == 4 and g.value(9) == -4
    assert g.game_motion()[:2] == g.counts() and axes(g.frame()) == (0, 0, 0)
    g.input(*[moved(0x7FFFFFFF, 0)] * 2)
    assert [axes(g.frame())[0] for _ in range(3)] == [0x7FFFFFFF, 0x7FFFFFFF, 0], "more than a long holds"
    # a click within one frame; a release and a press; two clicks
    g.input(moved(buttons=1), moved(buttons=2))
    assert [buttons(g.frame()) for _ in range(3)] == [[0], [], []]
    g.input(moved(buttons=3))
    assert [buttons(g.frame()) for _ in range(3)] == [[0], [], []]
    g.input(moved(buttons=4))
    assert buttons(g.frame()) == [1]
    g.input(moved(buttons=8), moved(buttons=4))
    assert [buttons(g.frame()) for _ in range(3)] == [[], [1], [1]]
    state["swap"] = 1
    assert buttons(g.frame()) == [0], "a left-handed mouse"
    state["swap"] = 0
    # the wheel: parts of a notch add up, and it rests between two turns
    g.input(*[turned(30)] * 3)
    assert axes(g.frame())[2] == 0
    g.input(turned(30), turned(120), turned(-600))
    assert [axes(g.frame())[2] for _ in range(3)] == [-360, 0, 0], "360 back"
    g.input(turned(120))
    assert axes(g.frame())[2] == 120
    g.input(turned(120))
    assert [axes(g.frame())[2] for _ in range(3)] == [0, 120, 0], "a notch right after another"
    # a menu takes the mouse, then it comes back; the button is still held
    g.method("Unacquire", "UEAAXPEAUHWND__@@_N@Z", [g.window, 0], "void")
    assert not g.acquired() and not g.game_motion()[3]
    g.input(moved(900, 900, buttons=1), moved(buttons=2), turned(120))
    assert g.acquire()
    s = g.frame()
    assert axes(s) == (0, 0, 0) and buttons(s) == [1], "what the menu got"
    # another window comes in front
    g.input(moved(9, 9))
    state["foreground"] = 0x1234
    s = g.frame()
    assert s == bytes(20) and not g.acquired() and not g.acquire()
    # a window without a size still has its mouse
    state["foreground"] = g.window
    assert g.acquire()
    w.u32(g.window + 0x24, 0)
    g.input(moved(9, 9))
    assert axes(g.frame()) == (9, 9, 0)


def dead_story(w):
    g = Game(w, registered=False, registers=0)
    g.thread((MOUSE,), (KEYBOARD,))
    g.device("Mouse")
    assert not g.acquire() and not g.acquired() and not g.acquire(), "a mouse that isn't registered must stay dead"
    text = b"".join(state["log"])
    assert text.count(b"the mouse can't be registered") == 1 and b"57" in text, text
    assert state["calls"].count("CreateThread") == 1
    g.device("Keyboard")
    assert not g.acquire() and b"the keyboard can't be registered" in b"".join(state["log"])


def keyboard_story(w):
    g = Game(w).device("Keyboard")
    down = lambda: [i for i, v in enumerate(g.frame()) if v]
    g.input(key(0x11), key(0x1E))
    g.input(key(0x1E, BREAK))
    state["foreground"] = 0x1234
    assert not g.acquire()
    state["foreground"] = g.window
    g.m.calls.clear()
    assert not g.acquire(win=0) and g.acquire() and g.acquire()
    assert not [c for c in g.m.calls if c[0] in ("Acquire", "SetCooperativeLevel", "GetDeviceState")], "DirectInput holds it"
    assert down() == [0x11], "a key that is held is down, and what was pressed before is not"
    g.input(key(0x11, BREAK), key(0x39), key(0x39, BREAK))
    assert [down() for _ in range(2)] == [[0x39], []], "a short press lasts one frame"
    # right-hand keys are their twins too, until something is bound to one
    for code, flags, own, twin, usage in ((0x1D, E0, 0x9D, 0x1D, 0xE4), (0x36, 0, 0x36, 0x2A, 0xE5), (0x38, E0, 0xB8, 0x38, 0xE6),
                                          (0x1C, E0, 0x9C, 0x1C, 0x58), (0x56, 0, 0x56, 0x2B, 0x64)):
        g.input(key(code, flags))
        assert down() == sorted((own, twin))
        assert g.value(usage) == 1.0
        assert down() == [own], f"{own:X} has a binding of its own"
        g.input(key(code, flags | BREAK), key(twin))
        assert down() == [twin]
        g.input(key(twin, BREAK))
        assert down() == []
    # Tab is Steam's with Shift, but only when Steam's overlay is there
    g.input(key(0x2A), key(0x0F), key(0x3C))
    assert down() == [0x0F, 0x2A]
    state["overlay"] = 1
    assert down() == [0x2A]
    g.input(key(0x2A, BREAK))
    assert down() == [0x0F, 0x3C]
    state["foreground"] = 0x1234
    assert down() == [] and not g.acquired()


def acquire_check(kind, *stories):
    def check(call):
        for story in stories:  # each from a fresh start of the program
            def item(w):
                story(w)
                g = Game(w).device(kind)
                return [g.obj, g.window, 1]
            call(item)
    return check


def update_check(kind, story):
    def item(w):
        story(w)
        return [Game(w).device(kind).obj, 0]
    return lambda call: call(item)


def unacquire_check(call):
    def item(w):
        g = Game(w).device("Mouse")
        assert g.acquire() and g.game_motion()[3]
        g.method("Unacquire", "UEAAXPEAUHWND__@@_N@Z", [g.window, 1], "void")
        assert g.acquired(), "keepMouse"
        g.method("Unacquire", "UEAAXPEAUHWND__@@_N@Z", [0, 1], "void")
        assert not g.acquired() and not g.game_motion()[3]
        return [g.obj, 0, 0]
    call(item)


CASES = []


def original(name, module=faithful):
    return next(c for c in module.CASES if c["name"] == name)


def case(name, check, same=(), module=faithful):
    c = original(name, module)
    CASES.append({"name": name, "ret": c["ret"], "fakes": c["fakes"], "imports": {**c.get("imports", {}), **IMPORTS},
                  "check": check, "same": list(same)})


def windows(item):
    """An input of the faithful tests, with the state that the stand-ins above need."""
    def setup(w):
        Game(w, registered=False)
        return item(w)
    return setup


TWINS = (0x58, 0x64, 0xE4, 0xE5, 0xE6)
case(sym("Mouse", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), acquire_check("Mouse", thread_story, mouse_story, dead_story),
     [windows(faithful.mouse_acquire(a, c, h, t, 1, 0)) for a, c, h, t in ((1, 1, 1, 1), (1, 1, 1, 0), (0, 1, 1, 0))])
case(sym("Mouse", "Unacquire", "UEAAXPEAUHWND__@@_N@Z"), unacquire_check,
     [(lambda w, h=h, k=k: [mouse(w, 0, acquired=0), window(w) if h else 0, k]) for h in (0, 1) for k in (0, 1)])
case(sym("Mouse", "UpdateDeviceState", "EEAAJK@Z"), update_check("Mouse", mouse_story))
case(sym("Keyboard", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), acquire_check("Keyboard", keyboard_story, dead_story),
     [windows(lambda w: [keyboard(w, acquired=1), window(w), 0]), windows(lambda w: [keyboard(w, acquired=0), 0, 0])])
case(sym("Keyboard", "UpdateDeviceState", "EEAAJK@Z"), update_check("Keyboard", keyboard_story))
name = sym("Keyboard", "GetInputValue", "UEAAMEW4FrameIndex@InputDriver@2@@Z")
case(name, update_check("Keyboard", keyboard_story),
     [i for n, i in enumerate(original(name)["inputs"]) if n >= 1024 or n // 4 not in TWINS])


# --- the driver
def lost(call):
    dev, driver_update = faithful.dev, faithful.driver_update
    for how in (0x100, 0x200):  # invalid, or without its DirectInput object
        inputs = driver_update([dev(answers={0x30: 1}), dev(answers={0x30: how}), dev(answers={0x30: 1})], taken=1)
        call(inputs)
        seen = [c for c in call.observed if c[0] in ("Acquire", "Disconnected", "Enumerate", "UpdateDeviceState", "ResetState")]
        assert [c[0] for c in seen] == ["Acquire", "UpdateDeviceState", "Acquire", "ResetState", "Disconnected", "Acquire",
                                        "UpdateDeviceState"] and seen[4][1] == 2, seen
        call(inputs, original=True)
        assert "Enumerate" in [c[0] for c in call.observed] and [c[0] for c in call.observed].count("Acquire") == 2


# Without the inputs in which a device is lost.
name = sym("Driver", "Update", "UEAAXMPEAVEventHandler@2@@Z")
update_inputs = original(name)["inputs"]
case(name, lost, [update_inputs[i] for i in (0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14)])


def pads_only(call):
    for kind, want in ((2, 0), (3, 0), (4, 1)):
        item = lambda w: [faithful.driver(w, [faithful.dev(answers={0x18: kind})]), 1]
        assert call(item) == want and call(item, original=True) == 1


case(sym("Driver", "IsGameController", "UEBA_NK@Z"), pads_only,
     [lambda w, i=i: [faithful.driver(w, [0, faithful.dev(valid=0)]), i] for i in (0, 1, 2, 3)])


# --- typed characters
def typed(call):
    def after(w, va, x):
        obj = manager.manager(w, chars=range(64, 128))
        w.m.call(va, [obj, x], "void")
        n, *chars = struct.unpack("<Q64H", w.read(obj + 0x78, 0x88))
        return chars[:n]

    def item(w):
        va, kept = w.m.recon.exports[ADD_CHARACTER], list(range(64, 128))
        assert after(w, va, 1) == kept and after(w, va, 65) == kept[1:] + [65] and after(w, va, 10) == kept[1:] + [13]
        assert after(w, w.va(ADD_CHARACTER), 1) == kept[1:], "the original should drop the oldest"
        return [manager.manager(w), 65]
    call(item)


ADD_CHARACTER = f"?AddKeyboardCharacter{manager.MANAGER}QEAAXG@Z"
KEPT = (8, 9, 10, 13)
XS = (*range(0x22), 0x7F, 0x20AC, 0xFFFF)
case(ADD_CHARACTER, typed, [i for n, i in enumerate(original(ADD_CHARACTER, manager)["inputs"])
                   if n // len(XS) < 2 or XS[n % len(XS)] >= 32 or XS[n % len(XS)] in KEPT], manager)


# --- sticks
def sticks(call):
    pads = xinput.pad(lx=16384, ly=-8192, rx=-32768, ry=32767), xinput.pad(lx=1)
    at = lambda index, frame=0: (lambda w: [xinput.driver(w, [xinput.info(pads)]), 1, index, frame])
    want = [16384 / 32767, -8192 / 32767, -1.0, 1.0]
    for i, v in enumerate(want):
        assert abs(call(at(16 + i)) - v) < 1e-6, f"stick axis {i}"
    assert call(at(16, 1)) > 0 and call(at(17, 1)) == 0
    assert call(at(16), original=True) == 0, "the original should miss half a stick's way"


name = xinput.sym("GetInputValue", "AEAAMKEW4FrameIndex@InputDriver@2@@Z")
case(name, sticks, [(lambda w, i=i, s=s: [xinput.driver(w, [xinput.info((s, s))]), 1, i, 0])
                    for i in (*range(16), 20, 255) for s in xinput.PADS_SEEN[::3]] + xinput.each(1, 0, 0), xinput)
