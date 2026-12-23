"""code/engine/input/inputcontroller.cpp: CInputController::Update, over stand-ins for HID::InputMapper's answers"""
import math
import random
import struct

rng = random.Random(5)
WORLD = 0x5FF400  # the answers, on the harness's sentinel page: 32 controls of value, down, pressed, released, triggered
EXECUTE = 0x5FF100
PRESSED, RELEASED, HOLD, REPEAT, SINGLE, PAIR, SINGLE_ALWAYS, PAIR_ALWAYS, CLICK, AFTER, BEFORE, TOUCHED, VOICE, DEVICE = \
    range(14)
X360, MOUSE = 0, 1


def answer(name, offset, client=1, handle=2):
    def fn(r):
        r.m.calls.append((name, r.arg(client) & 0xFFFFFFFF, r.arg(handle) & 0xFFFFFFFF))
        raw = r.read(WORLD + 8 * (r.arg(handle) & 31) + offset, 4)
        return ("f", struct.unpack("<f", raw)[0]) if offset == 0 else raw[0]
    return fn


def device_handle(r):
    r.write(r.arg(1), struct.pack("<II", 1, r.arg(2) & 0xFFFFFFFF))
    return r.arg(1)


def execute(r):
    r.m.calls.append(("Execute", r.read(r.arg(1), 0x29), r.arg(2) & 0xFF))


def curve(r):
    x = r.f32(1)
    r.m.calls.append(("curve", x))
    scale, offset = struct.unpack("<ff", r.read(r.arg(0), 8))
    return ("f", x * x * scale + offset)


def noted(name):
    return lambda r: r.m.calls.append((name, r.arg(0), r.arg(1) & 0xFFFFFFFF if name == "UI" else None))


OF = "W4ClientType@2@K@Z"
MAPPER = "@InputMapper@HID@@"
FAKES = {f"?DevicesAvailableTo{MAPPER}QEBA_NW4ClientType@2@@Z": lambda r: r.arg(1) & 0xFFFFFFFF != 3,
         f"?GetControlValue{MAPPER}QEAAM{OF}": answer("value", 0),
         f"?IsControlDown{MAPPER}QEAA_N{OF}": answer("down", 4),
         f"?IsControlPressed{MAPPER}QEAA_N{OF}": answer("pressed", 5),
         f"?IsControlReleased{MAPPER}QEAA_N{OF}": answer("released", 6),
         f"?IsSignalTriggered{MAPPER}QEBA_N{OF}": answer("triggered", 7),
         f"?GetDeviceHandleFromInputHandle{MAPPER}QEBA?AVCInputDeviceHandle@2@K@Z": device_handle,
         "?GetValue@CCurveObj@@QEBAMM@Z": curve,
         "?ReloadInputXMLFile@CInputController@@QEAAXXZ": noted("Reload"),
         "?ProcessUIInput@CInputController@@AEAAXK@Z": noted("UI"),
         "?GetFrameGameTime@CTimer@@QEBAMXZ": lambda r: ("f", 0.0166),
         EXECUTE: execute}
IMPORTS = {"sqrtf": lambda r: ("f", math.sqrt(r.f32(0))), "powf": lambda r: ("f", r.f32(0) ** r.f32(1))}


# A stick always has an outer dead zone: without one the original divides by zero, and NaN is left out.
def binding(action, *handles, kind=X360, priority=8, sensitivity=1.0, dead=(0.0, 1.0, 0.0), hold=0.0, click=0.0,
            last=(0.0, 0.0), sent=0, curve=None):
    return dict(action=action, handles=handles, kind=kind, priority=priority, sensitivity=sensitivity, dead=dead,
                hold=hold, click=click, last=last, sent=sent, curve=curve)


def pack(w, b):
    d = bytearray(0x88)
    struct.pack_into("<iii", d, 0, b["action"], b["priority"], b["kind"])
    d[0x10:0x20] = w.vector([struct.pack("<I", h) for h in b["handles"]])
    struct.pack_into("<4f", d, 0x2C, b["sensitivity"], *b["dead"])
    struct.pack_into("<4fB", d, 0x40, b["hold"], b["click"], *b["last"], b["sent"])
    if b["curve"] is not None:
        obj = w.alloc(struct.pack("<ff", *b["curve"])) if b["curve"] else 0
        d[0x78:0x88] = w.vector([struct.pack("<QQ", 77, w.alloc(struct.pack("<Q", obj)))])
    return bytes(d)


def scene(*blocs, values=(), states=(), ui=0, touch=1, accel=None, ignore=0, reload=0, command=1, mapper=1, moved=0,
          voice=0, terminal=1):
    """`values` of the controls from 0 on; `states`: (down, pressed, released, triggered) of each"""
    def setup(w):
        world = bytearray(256)
        for i, v in enumerate(values):
            struct.pack_into("<f", world, 8 * i, v)
        for i, s in enumerate(states):
            world[8 * i + 4:8 * i + 8] = bytes(s)
        w.write(WORLD, bytes(world))
        w.u64(w.va("?m_Instance@InputMapper@HID@@0PEAV12@EA"), 0x5000 if mapper else 0)
        w.u8(w.va("?s_IsReloadingHIDFileNeeded@InputManager@HID@@1_NA"), reload)
        w.u32(w.va("?ms_VoiceControllerIndex@CInputController@@0KA"), voice)
        d = bytearray(0x1B40)
        vtable = w.alloc(struct.pack("<QQ", 0, EXECUTE))
        struct.pack_into("<Q", d, 0x48, w.alloc(struct.pack("<Q", vtable)) if command else 0)
        d[0x110], d[0x148] = touch, ui
        struct.pack_into("<fB", d, 0x13C, accel or 0.0, accel is not None)
        struct.pack_into("<i", d, 0x1B20, moved)
        d[0x1B8:0x1C8] = w.vector([
            w.vector([pack(w, b) for b in bloc]) + struct.pack("<IIB7x", 0xAB00 + i, ignore if i == 0 else 0, 1)
            for i, bloc in enumerate(blocs)])
        return [w.alloc(bytes(d)), 0, terminal]
    return setup


INPUTS = [scene([binding(PRESSED, 0)], states=[(0, 1, 0, 0)], **k) for k in (
    dict(), dict(command=0), dict(mapper=0), dict(ui=1, terminal=0), dict(ui=1), dict(reload=1), dict(ignore=1))]
INPUTS += [scene()]
for s in [(d, p, r, t) for d in (0, 1) for p in (0, 1) for r in (0, 1) for t in (0, 1)]:
    INPUTS += [scene(*([binding(a, 0, 1, 2, hold=h, click=h, sent=c)] for a in
                       (PRESSED, RELEASED, HOLD, REPEAT, CLICK, AFTER, BEFORE, TOUCHED, VOICE, DEVICE)),
                     states=[s], values=[0.1, 0.7, -0.8], touch=c)
               for h in (0.0, 0.1, 0.35, 0.39, 0.4, 2.0) for c in (0, 1)]
INPUTS += [scene([binding(VOICE, 0, 1)], states=[(0, 0, 0, 0), (0, 0, 0, 1)], voice=v) for v in (0, 1)]
VALUES = [0.0, 0.1, 0.25, -0.25, 0.2500001, 0.9, -0.9, 0.95, 1.0, -1.0, 1.5]
for v in VALUES:
    INPUTS += [scene([binding(a, 0, dead=z, curve=c, kind=k)], values=[v]) for a in (SINGLE, SINGLE_ALWAYS)
               for z in ((0.0, 0.0, 0.0), (0.25, 0.9, 0.0)) for c in (None, (), (0.5, 0.1), (3.0, -0.2)) for k in (0, 1)]
    INPUTS += [scene([binding(a, 0, last=(v, 0.0), sent=s)], values=[v]) for a in (SINGLE, SINGLE_ALWAYS) for s in (0, 1)]
COUNTS = [(0, 0), (1, 0), (0, -1), (3, -4), (24, 32), (39, 8), (40, 0), (41, 3), (-400, 900), (16777217, 1)]
COUNTS += [(rng.randrange(-60, 60), rng.randrange(-60, 60)) for _ in range(30)]
for x, y in COUNTS:  # as the map has it: a pad that is always read, and a mouse whose repeated counts are dropped
    INPUTS += [scene([binding(PAIR_ALWAYS, 2, 3, dead=(0.2, 0.95, 0.1), curve=(1.0, 0.0)),
                      binding(PAIR, 0, 1, kind=MOUSE, sensitivity=0.0002, curve=c, last=la, sent=1)],
                     values=[x, y, 0.0, 0.0], accel=e, moved=mv)
               for c in (None, (0.8, 0.05)) for la in ((x, y), (x, y + 1), (x + 1, y)) for e in (None, 1.6) for mv in (0, 1)]
STICKS = [(0.0, 0.0), (0.1, 0.1), (0.2, 0.0), (1.0, 0.0), (0.0, -1.0), (0.7, 0.72), (0.05, 0.9), (-0.9, 0.12)]
STICKS += [(rng.uniform(-1, 1), rng.uniform(-1, 1)) for _ in range(60)]
for x, y in STICKS:
    INPUTS += [scene([binding(PAIR_ALWAYS, 0, 1, dead=z, curve=c, kind=rng.choice((0, 2)))], values=[x, y], moved=1)
               for z in ((0.2, 0.95, 0.1), (0.0, 1.0, 0.0), (0.2, 0.95, 0.0)) for c in (None, (0.8, 0.05), (3.0, -0.5))]
for _ in range(80):  # several bindings of a signal: the strongest wins
    INPUTS.append(scene(*([binding(rng.choice((PRESSED, SINGLE, SINGLE_ALWAYS, PAIR, PAIR_ALWAYS, DEVICE, TOUCHED, HOLD)),
                                   *(rng.randrange(8) for _ in range(3)), kind=rng.randrange(3),
                                   priority=rng.choice((8, 8, 3)), sent=rng.randrange(2), hold=1.0)
                           for _ in range(rng.randrange(5))] for _ in range(4)),
                        values=[rng.choice((0.0, 0.5, -0.5, 1.0, rng.uniform(-2, 2))) for _ in range(8)],
                        states=[tuple(rng.randrange(2) for _ in range(4)) for _ in range(8)]))
INPUTS += [scene(*([binding(PRESSED, 0)] for _ in range(n)), states=[(0, 1, 0, 0)]) for n in (127, 128, 129, 200)]

CASES = [{"name": "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z", "ret": "void", "inputs": INPUTS,
          "fakes": FAKES, "imports": IMPORTS}]
