"""code/engineservices/input/hid/hidinputmappercontrols.cpp: HID::Controls, over stand-ins for the drivers, for a control's
device and for the controls inside another"""
import itertools
import random
import struct

from test_hid_inputmanager import MANAGER, manager

rng = random.Random(3)
INPUT, DEVICE, CLIENT, DRIVER = 0x5FF600, 0x5FF700, 0x5FF800, 0x5FF900
# argument widths, and the kind of answer: the object keeps it at 8 + slot offset
INPUT_SLOTS = {0: ("delete", [4], "u"), 8: ("Clone", [], "u"), 0x18: ("GetControlDefinition", [8, 4], "u"),
               0x20: ("NeedsUpdate", [], "u"), 0x28: ("Update", ["f"], "u"), 0x30: ("OnDeviceConnected", [8], "u"),
               0x38: ("OnDeviceDisconnected", [8], "u"), 0x40: ("GetControlIdleTime", [], "f"),
               0x48: ("GetControlValue", [], "f"), 0x50: ("IsControlDown", [], "u"), 0x58: ("IsControlPressed", [], "u"),
               0x60: ("IsControlReleased", [], "u"), 0x68: ("IsSignalTriggered", [], "u"),
               0x70: ("StartRumble", [1, 8, "f", "f", "f"], "u"), 0x78: ("StopRumble", [1, "f"], "u"),
               0x80: ("GetDeviceHandle", [], "handle")}
DEVICE_SLOTS = {0: ("delete", [4], "u"), 8: ("Clone", [], "u"), 0x18: ("GetDeviceInfo", [], "info"),
                0x20: ("OnDeviceConnected", [8], "u"), 0x28: ("OnDeviceDisconnected", [8], "u"),
                0x30: ("GetIdleTime", [], "f"), 0x38: ("GetInputIndex", [4], "u"), 0x40: ("GetLowLevelInputIndex", [1], "u"),
                0x48: ("GetInputType", [1], "u"), 0x50: ("GetInputName", [1], "u"), 0x58: ("GetInputValue", [1], "f"),
                0x60: ("IsInputDown", [1], "u"), 0x68: ("IsInputPressed", [1], "u"), 0x70: ("IsInputReleased", [1], "u"),
                0x78: ("IsSignalTriggered", [1], "u"), 0x80: ("GetDeviceHandle", [], "handle"),
                0x88: ("StartRumble", [1, 8, "f", "f", "f"], "u"), 0x90: ("StopRumble", [1, "f"], "u")}
DRIVER_SLOTS = {0x28: ("GetDeviceType", [4], "u"), 0x30: ("GetDeviceSubType", [4], "u"),
                0x38: ("GetDeviceSpecificType", [4], "u"), 0x40: ("GetDeviceGUID", [4], "u"),
                0x50: ("GetDeviceName", [4], "u"), 0x58: ("GetDeviceIdleTime", [4], "f"), 0x70: ("GetInputType", [4, 1], "u"),
                0x78: ("GetInputValue", [4, 1], "f"), 0x80: ("GetInputName", [4, 1], "u"), 0x88: ("GetInputIndex", [4, 4], "u"),
                0xF0: ("StartRumble", [4, 1, 8, "f", "f", "f"], "u"), 0x130: ("GetLowLevelInputIndex", [4, 1], "u")}
WHO = {INPUT: "input", DEVICE: "device", DRIVER: "driver"}


def stand_in(page, offset, name, widths, kind):
    def fn(r):
        this = r.arg(0)
        args = [struct.pack("<f", r.f32(i + 1)) if n == "f" else r.arg(i + 1) & ((1 << 8 * n) - 1)
                for i, n in enumerate(widths)]
        r.m.calls.append((WHO[page], name, this, *args))
        at = this + 8 + offset
        if kind == "f":
            return ("f", struct.unpack("<f", r.read(at, 4))[0])
        if kind == "handle":
            r.write(r.arg(1), r.read(at, 8))
            return r.arg(1)
        if kind == "info":
            answer = r.m.u64(at)
            if answer:
                r.write(r.arg(1), "Pad".encode("utf-16-le") + b"\0\0")
                r.write(r.arg(1) + 0x10C, struct.pack("<III", 4, 5, 6))
            return answer
        return r.m.u64(at)
    return fn


FAKES = {page + o: stand_in(page, o, *spec) for page, slots in ((INPUT, INPUT_SLOTS), (DEVICE, DEVICE_SLOTS),
                                                               (DRIVER, DRIVER_SLOTS)) for o, spec in slots.items()}


def client_alloc(r):
    r.m.calls.append(("Alloc", r.arg(1), r.cstr(2), r.arg(3)))
    if r.m.u64(r.arg(0) + 8):
        return 0
    block = r.alloc(r.arg(1))
    r.write(block, b"\xCD" * r.arg(1))
    return block


def client_free(r):
    r.m.calls.append(("Free", r.arg(1)))
    return r.m.free(r.arg(1))


FAKES |= {CLIENT + 0x10: client_alloc, CLIENT + 0x18: client_free}
PUSH = "?PushBack@?$BaseSacVector@VInputInfo@Controls@HID@@VGearDefaultContainerInterface@Gear@@V?$TagMarker@$0A@@5@$0A@@" \
       "Gear@@QEAAXAEBVInputInfo@Controls@HID@@@Z"


def push(r):
    info = r.read(r.arg(1), 0x11D)
    names = [info[a:a + 0x80].decode("utf-16-le").split("\0")[0] for a in (0, 0x80)]  # what follows them is left over
    r.m.calls.append(("PushBack", r.arg(0), *names, info[0x100:]))


def handle_call(name, result, *widths):
    def fn(r):
        r.m.calls.append((name, r.arg(0), r.read(r.arg(1), 8), *(r.f32(i + 2) if n == "f" else r.arg(i + 2) & ((1 << 8 * n) - 1)
                                                                for i, n in enumerate(widths))))
        return r.arg(2) & 1 if result else 0
    return fn


FAKES |= {PUSH: push, f"?StopRumble{MANAGER}QEAAXVCInputDeviceHandle@2@EM@Z": handle_call("StopRumble", 0, 1, "f")}
FAKES |= {f"?{n}{MANAGER}QEAA_NVCInputDeviceHandle@2@EW4TestMode@InputDriver@2@@Z": handle_call(n, 1, 1, 4)
          for n in ("IsButtonDown", "IsButtonPressed", "IsButtonReleased")}


def make(page, w, answers=None):
    vtable = w.alloc(b"".join(struct.pack("<Q", page + 8 * i) for i in range(0x27 if page == DRIVER else 19)))
    d = bytearray(0x150)
    struct.pack_into("<Q", d, 0, vtable)
    for o, v in (answers or {}).items():
        struct.pack_into("<f" if isinstance(v, float) else "<Q", d, 8 + o, v)
    return w.alloc(bytes(d))


def client(w, fail=0):
    vtable = w.alloc(b"".join(struct.pack("<Q", CLIENT + 8 * i) for i in range(8)))
    w.u64(w.va("?Client@HID@@3PEAVClientInterface@1@EA"), w.alloc(struct.pack("<QQ", vtable, fail)))


def drivers(w, answers=None, last=(1, 7)):
    """The input manager, with one driver that answers, between one that answers 0 and none"""
    m = manager(w, drivers=[make(DRIVER, w), make(DRIVER, w, answers), 0], last=last)
    w.u64(w.va("?ms_instance@InputManager@HID@@1PEAV12@EA"), m)


def sym(cls, method, tail):
    return f"?{method}@{cls}@Controls@HID@@{tail}"


CASES = []


def case(name, ret, inputs):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "fakes": FAKES})


# --- Device, Mouse, Keyboard
GUIDS = [bytes(rng.randrange(256) for _ in range(16)) for _ in range(2)]
GUIDS += [GUIDS[0][:8] + GUIDS[1][8:], GUIDS[1][:8] + GUIDS[0][8:], bytes(16)]
NONE = (0xFFFFFFFF, 0xFFFFFFFF)


def device(w, cls="Device", handle=(1, 5), connected=1, guid=0):
    return w.alloc(struct.pack("<Q16sIIB7x", w.va(f"??_7{cls}@Controls@HID@@6B@"), GUIDS[guid], *handle, connected))


BOUND = [((1, 5), 1), ((1, 5), 0), (NONE, 1), ((0, 5), 1), ((2, 5), 1), ((3, 5), 1)]


def device_case(method, tail, ret, answers, *args):
    def setup(w, h, c):
        drivers(w, answers(w) if callable(answers) else answers)
        return [device(w, handle=h, connected=c), *args]
    case(sym("Device", method, tail), ret, [(lambda w, h=h, c=c: setup(w, h, c)) for h, c in BOUND])


def text(w, s):
    return w.alloc(s.encode("utf-16-le") + b"\0\0")


case("??1Device@Controls@HID@@UEAA@XZ", "void", [lambda w: [device(w, "Mouse")]])
for cls, tail in (("Device", "UEBAPEAV123@XZ"), ("Mouse", "UEBAPEAVDevice@23@XZ"), ("Keyboard", "UEBAPEAVDevice@23@XZ")):
    case(sym(cls, "Clone", tail), "ptr", [(lambda w, c=cls, f=f: (client(w, f), [device(w, c)])[1]) for f in (0, 1)])
    case(f"??_G{cls}@Controls@HID@@UEAAPEAXI@Z", "ptr", [(lambda w, c=cls, f=f: (client(w), [device(w, c), f])[1])
                                                        for f in (0, 1)])
case(sym("Device", "ToString", "UEBAXPEAD@Z"), "void", [lambda w: [device(w), w.cstr("abc")]])
device_case("GetInputType", "UEAA?AW4InputType@3@E@Z", "u32", {0x70: 2}, 200)
device_case("GetLowLevelInputIndex", "UEAAJE@Z", "u32", {0x130: 77}, 200)
device_case("GetInputName", "UEAAPEBGE@Z", "ptr", lambda w: {0x80: text(w, "Fire")}, 200)
CASES[-1]["inputs"].pop(3)  # these two answer with the literal "", whose address is the linker's
del CASES[-1]["inputs"][-2:]
device_case("GetIdleTime", "UEAAMXZ", "float", {0x58: 3.5})
CASES[-1]["inputs"] += [(lambda w, la=la: (drivers(w, {0x58: 3.5}, la), [device(w)])[1]) for la in ((2, 7), (3, 7), (0, 7))]
device_case("GetInputIndex", "UEAAJW4SpecificInput@3@@Z", "u32", {0x88: 77}, 2)
device_case("GetInputValue", "UEAAME@Z", "float", {0x78: -0.75}, 200)
for method in ("IsInputDown", "IsInputPressed", "IsInputReleased"):
    device_case(method, "UEAA_NE@Z", "bool", {}, 201)
    device_case(method, "UEAA_NE@Z", "bool", {}, 200)
    CASES[-2]["inputs"] += CASES.pop()["inputs"]
RUMBLE = (3, 0x12345678, ("f", 0.5), ("f", 0.25), ("f", 0.125))
device_case("StartRumble", "UEAAXEAEBV?$CSmartPtr@VIRumbleController@HID@@@@MMM@Z", "void", {}, *RUMBLE)
device_case("StopRumble", "UEAAXEM@Z", "void", {}, 3, ("f", 0.5))
device_case("IsSignalTriggered", "UEBA_NE@Z", "bool", {}, 3)


def with_out(size):
    """Memory for what a method writes to its second argument"""
    return lambda w: w.alloc(b"\xCD" * size)


case(sym("Device", "GetDeviceHandle", "UEBA?AVCInputDeviceHandle@3@XZ"), "ptr", [
    lambda w: [device(w, handle=(3, 9)), with_out(8)(w)]])


def info_inputs():
    def setup(w, h, c, name):
        drivers(w, {0x28: 4, 0x30: 2, 0x38: 3, 0x50: 0 if name is None else text(w, name)})
        return [device(w, handle=h, connected=c), with_out(0x120)(w)]
    return [(lambda w, h=h, c=c: setup(w, h, c, "Pad")) for h, c in BOUND] + [
        (lambda w, n=n: setup(w, (1, 5), 1, n)) for n in (None, "", "x" * 62, "x" * 63, "x" * 64, "x" * 99)]


case(sym("Device", "GetDeviceInfo", "UEBA_NAEAVInputInfo@23@@Z"), "bool", info_inputs())
EVENTS = [(1, 5), (0, 5), (1, 6), (2, 5), (3, 5), NONE]


def connected(cls, handle, event, answers, was=0, guid=0):
    def setup(w):
        drivers(w, {o: a(w) if callable(a) else a for o, a in answers.items()})
        return [device(w, cls, handle, was, guid), struct.pack("<II", *event)]
    return setup


case(sym("Device", "OnDeviceConnected", "UEAA_NAEBUDeviceEvent@3@@Z"), "bool", [
    connected("Device", h, e, {0x40: lambda w: w.alloc(GUIDS[0])}, was) for h in ((1, 5), NONE) for e in EVENTS
    if h == NONE or e != NONE for was in (0, 1) if e[0] != 0 or h != NONE]
    + [connected("Device", NONE, (1, 5), {0x40: lambda w, a=a: w.alloc(GUIDS[a])}, guid=b) for a in range(5) for b in range(5)]
    + [connected("Device", NONE, (2, 5), {}, guid=4)])
case(sym("Device", "OnDeviceDisconnected", "UEAAXAEBUDeviceEvent@3@@Z"), "void", [
    connected("Device", h, e, {}, was) for h in ((1, 5), NONE) for e in EVENTS for was in (0, 1)])
for cls in ("Mouse", "Keyboard"):
    case(sym(cls, "OnDeviceConnected", "UEAA_NAEBUDeviceEvent@3@@Z"), "bool", [
        connected(cls, h, e, {0x28: t}, was) for h in ((1, 5), NONE) for e in EVENTS for t in (2, 3, 4) for was in (0, 1)])

# --- Input
VTABLE = lambda w, cls: struct.pack("<Q", w.va(f"??_7{cls}@Controls@HID@@6B@"))
DEVICE_ANSWERS = {0x18: 1, 0x20: 1, 0x30: 2.5, 0x38: 0x1234, 0x40: 88, 0x48: 2, 0x58: -0.5, 0x60: 1, 0x68: 1, 0x70: 1,
                  0x78: 1, 0x80: 0x500000003}


def input_(w, has=1, index=9, specific=0, **answers):
    given = {**DEVICE_ANSWERS, **{int(k[1:], 16): v for k, v in answers.items()}}
    return w.alloc(VTABLE(w, "Input") + struct.pack("<QB3xI", make(DEVICE, w, given) if has else 0, index, specific))


case("??0Input@Controls@HID@@QEAA@AEBVDevice@12@E@Z", "ptr", [
    lambda w: [with_out(0x18)(w), make(DEVICE, w, {8: 0x777}), 200]])
case("??1Input@Controls@HID@@UEAA@XZ", "void", [(lambda w, h=h: [input_(w, h)]) for h in (0, 1)])
case("??_GInput@Controls@HID@@UEAAPEAXI@Z", "ptr", [
    (lambda w, h=h, f=f: (client(w), [input_(w, h), f])[1]) for h in (0, 1) for f in (0, 1)])
case(sym("Input", "Clone", "UEBAPEAVAbstractInput@23@XZ"), "ptr", [
    (lambda w, f=f: (client(w, f), [input_(w, index=77, specific=2, x8=0x777)])[1]) for f in (0, 1)])
FLAGS = [*range(9), 0x10, 0x15]
DEFINITION = "UEBAXAEAV?$Array@VInputInfo@Controls@HID@@@3@W4DefinitionFlags@AbstractInput@23@@Z"


def named(w, name):
    p = input_(w, x50=0 if name is None else text(w, name))
    return p


case(sym("Input", "GetControlDefinition", DEFINITION), "void", [
    (lambda w, f=f: [named(w, "Fire"), 0x5000, f]) for f in FLAGS]
    + [(lambda w, n=n: [named(w, n), 0x5000, 0]) for n in (None, "", "y" * 63, "y" * 64, "y" * 90)]
    + [lambda w: [input_(w, index=255), 0x5000, 0], lambda w: [input_(w, 0), 0x5000, 0],
       lambda w: [input_(w, x18=0), 0x5000, 0], lambda w: [input_(w, index=254), 0x5000, 0]])
CONNECT = "UEAAXAEBUDeviceEvent@3@@Z"
case(sym("Input", "OnDeviceConnected", CONNECT), "void", [
    (lambda w, h=h, y=y, s=s, i=i: [input_(w, h, specific=s, x20=y, x38=i), 0x6000])
    for h in (0, 1) for y in (0, 1) for s in (0, 1, 2) for i in (0x1234, 0xFFFFFFFF)])
SIMPLE = [(lambda w, h=h, a=a: [input_(w, h, **a)]) for h in (0, 1)
          for a in ({}, dict(x60=0, x68=0, x70=0, x78=0, x58=0.0, x30=-1.0))]
for method, tail, ret in (("GetControlIdleTime", "UEAAMXZ", "float"), ("GetControlValue", "UEAAMXZ", "float"),
                          ("IsControlDown", "UEAA_NXZ", "bool"), ("IsControlPressed", "UEAA_NXZ", "bool"),
                          ("IsControlReleased", "UEAA_NXZ", "bool"), ("IsSignalTriggered", "UEBA_NXZ", "bool")):
    case(sym("Input", method, tail), ret, SIMPLE)
START = "UEAAXEAEBV?$CSmartPtr@VIRumbleController@HID@@@@MMM@Z"
HANDLE = "UEBA?AVCInputDeviceHandle@3@XZ"
case(sym("Input", "OnDeviceDisconnected", CONNECT), "void", [(lambda w, h=h: [input_(w, h), 0x6000]) for h in (0, 1)])
case(sym("Input", "StartRumble", START), "void", [(lambda w, h=h: [input_(w, h), *RUMBLE]) for h in (0, 1)])
case(sym("Input", "StopRumble", "UEAAXEM@Z"), "void", [(lambda w, h=h: [input_(w, h), 3, ("f", 0.5)]) for h in (0, 1)])
case(sym("Input", "GetDeviceHandle", HANDLE), "ptr", [lambda w: [input_(w), with_out(8)(w)]])

# --- NullInput
null = lambda w: w.alloc(VTABLE(w, "NullInput"))
case("??0NullInput@Controls@HID@@QEAA@XZ", "ptr", [lambda w: [with_out(8)(w)]])
case(sym("NullInput", "Clone", "UEBAPEAVAbstractInput@23@XZ"), "ptr", [
    (lambda w, f=f: (client(w, f), [null(w)])[1]) for f in (0, 1)])
case(sym("NullInput", "GetControlIdleTime", "UEAAMXZ"), "float", [lambda w: [null(w)]])
case(sym("NullInput", "GetDeviceHandle", HANDLE), "ptr", [lambda w: [null(w), with_out(8)(w)]])


# --- Or, And, Neg: controls over controls
def inner(w, answers):
    return 0 if answers is None else make(INPUT, w, answers)


def over(cls, *parts):
    return lambda w: w.alloc(VTABLE(w, cls) + b"".join(struct.pack("<Q", inner(w, p)) for p in parts))


ANY = {8: 0x777, 0x20: 1, 0x40: 2.0, 0x48: 0.5, 0x50: 1, 0x58: 1, 0x60: 1, 0x80: 0x500000003}
VALUES = [0.0, 0.5, -0.5, 1.0, -1.0, 0.25, -0.0]
IDLE = [-1.0, 0.0, 1.0, 2.0, -0.5]


def over_case(cls, method, tail, ret, objects, *args):
    case(sym(cls, method, tail), ret, [(lambda w, o=o: [o(w), *(a(w) if callable(a) else a for a in args)]) for o in objects])


for cls in ("Or", "And", "Neg"):
    n = 1 if cls == "Neg" else 2
    HAS = [over(cls, *p) for p in itertools.product((None, ANY), repeat=n)]
    full = over(cls, *[ANY] * n)
    case(f"??0{cls}@Controls@HID@@QEAA@AEBVAbstractInput@12@{'0' if n == 2 else ''}@Z", "ptr", [
        lambda w, n=n: [with_out(8 + 8 * n)(w), *(make(INPUT, w, {8: 0x700 + i}) for i in range(n))]])
    case(f"??1{cls}@Controls@HID@@UEAA@XZ", "void", [(lambda w, o=o: [o(w)]) for o in HAS])
    case(f"??_G{cls}@Controls@HID@@UEAAPEAXI@Z", "ptr", [(lambda w, f=f, o=full: (client(w), [o(w), f])[1]) for f in (0, 1)])
    case(sym(cls, "Clone", "UEBAPEAVAbstractInput@23@XZ"), "ptr", [
        (lambda w, f=f, o=full: (client(w, f), [o(w)])[1]) for f in (0, 1)])
    over_case(cls, "ToString", "UEBAXPEAD@Z", "void", [full], lambda w: w.cstr("abc"))
    case(sym(cls, "GetControlDefinition", DEFINITION), "void", [
        (lambda w, o=o, f=f: [o(w), 0x5000, f]) for o in HAS for f in FLAGS])
    over_case(cls, "OnDeviceConnected", CONNECT, "void", HAS, 0x6000)
    over_case(cls, "OnDeviceDisconnected", CONNECT, "void", HAS, 0x6000)
    over_case(cls, "Update", "UEAAXM@Z", "void", HAS, ("f", 0.0166))
    over_case(cls, "StartRumble", START, "void", HAS, *RUMBLE)
    over_case(cls, "StopRumble", "UEAAXEM@Z", "void", HAS, 3, ("f", 0.5))
    over_case(cls, "GetDeviceHandle", HANDLE, "ptr", HAS, with_out(8))
    floats = lambda o, vs: [over(cls, *({o: v} for v in p)) for p in itertools.product(vs, repeat=n)]
    over_case(cls, "GetControlIdleTime", "UEAAMXZ", "float", HAS + floats(0x40, IDLE))
    over_case(cls, "GetControlValue", "UEAAMXZ", "float", HAS + floats(0x48, VALUES))
    bits = [over(cls, *({0x20: a, 0x50: a, 0x58: b, 0x60: c} for a, b, c in p))
            for p in itertools.product(itertools.product((0, 1), repeat=3), repeat=n)]
    for method in ("NeedsUpdate", "IsControlDown", "IsControlPressed", "IsControlReleased"):
        over_case(cls, method, "UEAA_NXZ", "bool", HAS + bits)
