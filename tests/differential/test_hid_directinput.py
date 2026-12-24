"""code/platforms/windows/engineservices/input/hid: HID::DirectInput*

The DirectInput device is an object of ours whose methods are stubs: each call is recorded with its arguments, and its
result comes from the object, so that it can differ from input to input. Windows are objects too.
"""
import random
import struct

from unicorn.x86_const import UC_X86_REG_RSP as X86_RSP

rng = random.Random(7)
DEVICE_SIZE = {"Device": 0x840, "Keyboard": 0xA40, "Mouse": 0x898, "Joystick": 0x8F0, "GameController": 0x920}
COM = 0x5FF100  # the stubs' addresses, on the harness's sentinel page
SLOTS = ["QueryInterface", "AddRef", "Release", "GetCapabilities", "EnumObjects", "GetProperty", "SetProperty",
         "Acquire", "Unacquire", "GetDeviceState", "GetDeviceData", "SetDataFormat", "SetEventNotification",
         "SetCooperativeLevel", "GetObjectInfo", "GetDeviceInfo", "RunControlPanel", "Initialize", "CreateEffect",
         "EnumEffects", "GetEffectInfo", "GetForceFeedbackState", "SendForceFeedbackCommand",
         "EnumCreatedEffectObjects", "Escape", "Poll"]
ARGS = {"GetDeviceState": 2, "SetDataFormat": 1, "SetCooperativeLevel": 2, "GetObjectInfo": 3, "GetDeviceInfo": 1}
HR_OK, HR_FALSE, HR_LOST, HR_NOTACQUIRED, HR_PRIO, HR_PENDING, HR_UNPLUGGED = (
    0, 1, 0x8007001E, 0x8007000C, 0x80070005, 0x8000000A, 0x80040209)
RESULTS = [HR_OK, HR_FALSE, HR_LOST, HR_NOTACQUIRED, HR_PRIO, HR_PENDING, HR_UNPLUGGED, 0x80004005]
NAMES = ["Button 0", "Taste 12 (links)", "X-axis", "", "9", "A" * 40, "Key 007 of 9", " (ZEHNERTASTATUR)", "Num /"]


def com_call(slot):
    name = SLOTS[slot]

    def fn(r):
        this = r.arg(0)
        args = [r.m.canon(r.arg(i + 1)) & 0xFFFFFFFFFFFFFFFF for i in range(ARGS.get(name, 0))]
        if name in ("GetObjectInfo", "GetDeviceState"):  # a stack buffer's address depends on the compiler
            i = 0 if name == "GetObjectInfo" else 1
            args[i] = args[i] if args[i] >= 0x10000000 else "stack"
            args = [a & 0xFFFFFFFF if isinstance(a, int) and j != i else a for j, a in enumerate(args)]
        if name == "SetCooperativeLevel":
            args[1] &= 0xFFFFFFFF
        r.m.calls.append((name, *args))
        result = struct.unpack("<I", r.read(this + 8 + 4 * slot, 4))[0]
        ok = not result >> 31
        if name == "GetDeviceState" and ok:
            r.write(r.arg(2), r.read(r.m.u64(this + 0x80), r.arg(1) & 0xFFFFFFFF))
        if name == "GetObjectInfo":
            r.m.calls.append(("size", r.read(r.arg(1), 4)))
            offset = r.arg(2) & 0xFFFFFFFF
            if r.m.u64(this + 0x88) >> (offset % 64) & 1:
                return 0x80070002
            if ok:
                text = NAMES[(offset + r.m.u64(this + 0x90)) % len(NAMES)].encode("utf-16-le") + b"\0\0"
                r.write(r.arg(1) + 0x20, text)
        if name == "GetDeviceInfo" and ok:
            r.write(r.arg(1) + 0x28, "HID-compliant mouse\0".encode("utf-16-le"))
        return result
    return fn


CLIENT = COM + 0x100
DIRECT_INPUT = COM + 0x200
SOFT = COM + 0x300  # the methods of a stand-in for a whole HID::DirectInputDevice


def client_alloc(r):
    r.m.calls.append(("Alloc", r.arg(1), r.cstr(2), r.arg(3)))
    return r.alloc(r.arg(1)) if r.arg(1) != r.m.u64(r.arg(0) + 8) else 0


def client_free(r):
    r.m.calls.append(("Free", r.arg(1)))
    return r.m.free(r.arg(1))


def create_device(r):
    r.m.calls.append(("CreateDevice", r.read(r.arg(1), 16), r.arg(3)))
    result = r.m.u64(r.arg(0) + 8) & 0xFFFFFFFF
    r.write(r.arg(2), struct.pack("<Q", r.m.u64(r.arg(0) + 0x10)))
    return result


SOFT_NAMES = {0: "delete", 8: "Setup", 0x10: "ResetState", 0x18: "GetType", 0x20: "GetSubType", 0x28: "GetSpecificType",
              0x30: "Acquire", 0x38: "Unacquire", 0x40: "IsIdle", 0x48: "GetInputValue", 0x50: "_GetInputName",
              0x58: "GetInputCount", 0x60: "GetInputType", 0x68: "GetInputIndex", 0x70: "GetLowLevelInputIndex",
              0x78: "GetInputAnalogThreshold", 0x80: "IsMouseCaptured", 0x88: "SetMouseExclusive",
              0x90: "HasThereBeenAnyKeyInput", 0x98: "UpdateDeviceState", 0xA0: "UpdateDeviceIdleState"}
# argument widths: the upper part of a narrow argument's register is whatever the caller left there
SOFT_ARGS = {0: [4], 8: [8], 0x10: [1], 0x30: [8, 1], 0x38: [8, 1], 0x48: [1, 4], 0x50: [1], 0x60: [1], 0x68: [4],
             0x70: [1], 0x78: [1], 0x88: [1, 8], 0x98: [4], 0xA0: [4]}


def soft_call(offset):
    """A device method: recorded; the result is the double (for float results) or integer in the object's tail."""
    def fn(r):
        args = [r.arg(i + 1) & ((1 << 8 * n) - 1) for i, n in enumerate(SOFT_ARGS.get(offset, []))]
        this = r.arg(0)
        r.m.calls.append((SOFT_NAMES[offset], this, *args))
        at = this + 0x900 + offset
        if offset == 0:
            return 0
        if offset == 0x30:  # may lose the device: bits 8 and 9 of the answer
            v = r.m.u64(at)
            if v >> 8 & 1:
                r.write(this + 0x83C, b"\0")
            if v >> 9 & 1:
                r.write(this + 0x828, bytes(8))
            return v & 1
        if offset in (0x48, 0x78):
            extra = 8 * args[1] if offset == 0x48 else 0
            return ("f", struct.unpack("<f", r.read(at + (0x200 if extra else 0), 4))[0])
        return r.m.u64(at)
    return fn


FAKES = {COM + 8 * i: com_call(i) for i in range(len(SLOTS))}
FAKES |= {CLIENT + 0x10: client_alloc, CLIENT + 0x18: client_free, DIRECT_INPUT + 0x18: create_device}
FAKES |= {SOFT + o: soft_call(o) for o in SOFT_NAMES}


def wide(s):
    return s.encode("utf-16-le") + b"\0\0"


def swprintf(r):
    r.m.calls.append(("swprintf", r.arg(1)))
    assert r.m.wstr(r.arg(2)) == "%d"
    text = str(r.i32(3))
    r.write(r.arg(0), wide(text))
    return len(text)


FAKES["swprintf"] = swprintf


# windows: {parent, style, rect, origin, readable}
def window(w, width=1920, height=1080, origin=(100, 50), parent=0, style=0, readable=1):
    return w.alloc(struct.pack("<QIiiiiiiI", parent, style, 0, 0, width, height, *origin, readable))


def get_client_rect(r):
    r.m.calls.append(("GetClientRect", r.arg(0)))
    if not r.arg(0) or not struct.unpack("<I", r.read(r.arg(0) + 0x24, 4))[0]:
        return 0
    r.write(r.arg(1), r.read(r.arg(0) + 12, 16))
    return 1


def move(sign):
    def fn(r):
        if not r.arg(0):
            return 0
        dx, dy = struct.unpack("<ii", r.read(r.arg(0) + 0x1C, 8))
        x, y = struct.unpack("<ii", r.read(r.arg(1), 8))
        r.write(r.arg(1), struct.pack("<ii", x + sign * dx, y + sign * dy))
        return 1
    return fn


def seen(name, result=1):
    def fn(r):
        r.m.calls.append((name, r.arg(0) & 0xFFFFFFFF, r.arg(1) & 0xFFFFFFFF))
        return result
    return fn


def clip(r):
    r.m.calls.append(("ClipCursor", r.read(r.arg(0), 16) if r.arg(0) else None))
    return 1


CURSOR_AT = COM + 0x800  # where the setup leaves the cursor


def cursor(w, x, y):
    w.write(CURSOR_AT, struct.pack("<ii", x, y))


def get_cursor(r):
    r.m.calls.append(("GetCursorPos",))
    r.write(r.arg(0), r.read(CURSOR_AT, 8))
    return 1


IMPORTS = {"GetClientRect": get_client_rect, "ClientToScreen": move(1), "ScreenToClient": move(-1), "ClipCursor": clip,
           "GetCursorPos": get_cursor, "SetCursorPos": seen("SetCursorPos"),
           "GetWindowLongA": lambda r: struct.unpack("<I", r.read(r.arg(0) + 8, 4))[0]
           if r.arg(1) & 0xFFFFFFFF == 0xFFFFFFF0 else 0,
           "GetParent": lambda r: r.m.u64(r.arg(0)),
           "IsWindow": lambda r: struct.unpack("<I", r.read(r.arg(0) + 0x24, 4))[0],
           "SetEvent": seen("SetEvent"),
           "sscanf": lambda r: scan(r)}


def scan(r):
    """sscanf of a GUID"""
    text = r.cstr(0).decode()
    parts = [text[0:8], text[9:13], text[14:18]] + [text[i:i + 2] for i in (19, 21, 24, 26, 28, 30, 32, 34)]
    for i, p in enumerate(parts):
        r.write(r.arg(2 + i), struct.pack("<I", int(p, 16)))
    return len(parts)


def device_com(w, state=b"", results=None, missing=0, names=0):
    """An IDirectInputDevice8W: `results` by method name, `missing` a mask of object offsets it hasn't."""
    vtable = w.alloc(b"".join(struct.pack("<Q", COM + 8 * i) for i in range(len(SLOTS))))
    data = w.alloc(state + bytes(0x100))
    codes = b"".join(struct.pack("<I", (results or {}).get(n, 0)) for n in SLOTS)
    return w.alloc((struct.pack("<Q", vtable) + codes).ljust(0x80, b"\0") + struct.pack("<QQQ", data, missing, names))


def client(w, fail=0):
    vtable = w.alloc(b"".join(struct.pack("<Q", CLIENT + 8 * i) for i in range(8)))
    w.u64(w.va("?Client@HID@@3PEAVClientInterface@1@EA"), w.alloc(struct.pack("<QQ", vtable, fail)))


def base(w, kind, com, frame=0, idle=0.0, subtype=1, valid=1, notified=0, acquired=1, tail=b"", names=()):
    """A HID::DirectInput<kind>"""
    d = bytearray(DEVICE_SIZE[kind])
    struct.pack_into("<Q", d, 0, w.va(f"??_7DirectInput{kind}@HID@@6B@"))
    for i, s in names:
        struct.pack_into("<Q", d, 8 + 8 * i, w.alloc(wide(s)))
    d[0x808:0x828] = bytes(range(1, 33))
    struct.pack_into("<QIfI3B", d, 0x828, com, frame, idle, subtype, valid, notified, acquired)
    d[0x840:0x840 + len(tail)] = tail
    return w.alloc(bytes(d))


def keyboard(w, com=None, keys=None, **kw):
    state = bytes(512) if keys is None else keys
    return base(w, "Keyboard", device_com(w) if com is None else com, tail=state, **kw)


def mouse_state(x=0, y=0, z=0, buttons=bytes(8)):
    return struct.pack("<iii", x, y, z) + bytes(buttons)


def mouse(w, com=None, states=None, win=0, clip_win=0, cur=(0, 0), pos=(0.5, 0.5), scale=1.0, size=(0, 0), exclusive=0,
          **kw):
    tail = b"".join(states or (mouse_state(), mouse_state()))
    tail += struct.pack("<QQiiffIiiB", clip_win, win, *cur, *pos, struct.unpack("<I", struct.pack("<f", scale))[0],
                        *size, exclusive)
    return base(w, "Mouse", device_com(w) if com is None else com, tail=tail, **kw)


def joy_state(axes=(0x8000,) * 6, sliders=(0x8000,) * 2, hats=(0xFFFFFFFF,) * 4, buttons=bytes(32)):
    return struct.pack("<8i4I", *axes, *sliders, *hats) + bytes(buttons)


def joystick(w, com=None, states=None, flags=(1, 1, 0, 0), has=(1,) * 8, kind="Joystick", mapping=b"", **kw):
    tail = b"".join(states or (joy_state(), joy_state())) + bytes(flags) + bytes(has) + bytes(4) + mapping
    return base(w, kind, device_com(w) if com is None else com, tail=tail, **kw)


def sym(cls, method, tail):
    return f"?{method}@DirectInput{cls}@HID@@{tail}"


CASES = []


def case(name, ret, inputs, **kw):
    fakes = {**FAKES, **kw.pop("fakes", {})}
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "fakes": fakes, "imports": IMPORTS, **kw})


def random_mouse():
    big = [0, 1, -1, 2, -2, 5, -120, 120, 32767, -32768, 65536, 0x7FFFFFFF, -0x80000000, 16777217]
    return mouse_state(*(rng.choice(big + [rng.randrange(-300, 300)]) for _ in range(3)),
                       bytes(rng.choice([0, 0, 0, 0x80, 0x7F, 1]) for _ in range(8)))


def random_joy():
    v = lambda: rng.choice([0, 0xFFFF, 0x8000, 0x7FFF, 0x8000 + 0x1555, 0x8000 + 0x1556, 0x8000 - 0x1555,
                            0x8000 - 0x1556, 0x7FE, 0x7FF, 0x800, 0xFFFF - 0x7FF, 0xFFFF - 0x800, 0x12345,
                            rng.randrange(65536)])
    h = lambda: rng.choice([0xFFFF, 0xFFFFFFFF, 0, 4499, 4500, 9000, 13500, 18000, 22500, 27000, 31500, 35999, 65534])
    return joy_state([v() for _ in range(6)], [v(), v()], [h() for _ in range(4)],
                     bytes(rng.choice([0, 0, 0x80, 0x7F]) for _ in range(32)))


# --- DirectInputDevice
GUIDS = [bytes(rng.randrange(256) for _ in range(16)) for _ in range(4)]


def raw(size):
    return lambda w: w.alloc(b"\xCD" * size)


case("??0DirectInputDevice@HID@@QEAA@AEBVGUID@1@0E@Z", "ptr", [
    (lambda w, t=t: [raw(0x840)(w), GUIDS[0], GUIDS[1], t]) for t in [*range(0x10, 0x1E), 0, 255]])
case("??1DirectInputDevice@HID@@UEAA@XZ", "void", [
    (lambda w, a=a, c=c: [base(w, "Device", device_com(w) if c else 0, acquired=a, names=[(0, "a"), (9, "b"), (255, "c")])])
    for a in (0, 1) for c in (0, 1)])


def direct_input(w, result=0, device=None):
    vtable = w.alloc(b"".join(struct.pack("<Q", DIRECT_INPUT + 8 * i) for i in range(5)))
    return w.alloc(struct.pack("<QQQ", vtable, result, device_com(w) if device is None else device))


def setup_inputs(make, methods=()):
    out = [lambda w: [make(w, None), 0]]
    for have in (0, 1):
        out.append(lambda w, h=have: [make(w, None if h else 0), direct_input(w)])
    out += [lambda w: [make(w, 0), direct_input(w, 0x80004005)], lambda w: [make(w, 0), direct_input(w, 0, 0)]]
    out += [(lambda w, r=r: [make(w, 0), direct_input(w, 0, device_com(w, results={"SetDataFormat": r}))])
            for r in (1, 0x80004005)]
    out += [(lambda w, m=m, n=n: [make(w, 0), direct_input(w, 0, device_com(w, missing=m, names=n))])
            for m, n in [(0, 3), (0xFFFFFFFFFFFFFFFF, 0), *((rng.getrandbits(64), rng.randrange(9)) for _ in range(6))]]
    return out


old_names = [(0, "old"), (12, "older")]
case(sym("Device", "Setup", "UEAA_NPEAUIDirectInput8W@@@Z"), "bool", setup_inputs(
    lambda w, com: mouse(w, com, notified=1, idle=3.0, states=[random_mouse_fixed, random_mouse_fixed])))
random_mouse_fixed = mouse_state(5, 6, 7, bytes([0x80] * 8))
case(sym("Device", "GetSubType", "UEBA?AW4DeviceSubType@2@XZ"), "u32", [
    (lambda w, t=t: [base(w, "Device", 0, subtype=t)]) for t in range(1, 6)])
case(sym("Device", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), "bool", [
    (lambda w, r=r, a=a: [base(w, "Device", device_com(w, results={"Acquire": r}), acquired=a), 0, 1])
    for r in RESULTS for a in (0, 1)] + [lambda w: [base(w, "Device", 0), 0, 1]])
UNACQUIRE = [(a, c, h, k) for a in (0, 1) for c in (0, 1) for h in (0, 1) for k in (0, 1)]
case(sym("Device", "Unacquire", "UEAAXPEAUHWND__@@_N@Z"), "void", [
    (lambda w, a=a, c=c, h=h, k=k: [base(w, "Device", device_com(w) if c else 0, acquired=a), window(w) if h else 0, k])
    for a, c, h, k in UNACQUIRE])
case(sym("Device", "UpdateStatus", "QEAAXJ@Z"), "void", [
    (lambda w, r=r: [base(w, "Device", device_com(w)), r]) for r in RESULTS + [0x7FFFFFFF, 0x80000000, 0x80070015]])


def update(state, result, frame, acquired=1, com=1):
    return lambda w: [mouse(w, device_com(w, state, {"GetDeviceState": result}) if com else 0, win=window(w),
                            states=[random_mouse_fixed, mouse_state(9, 9, 9)], frame=frame, idle=1.5,
                            acquired=acquired), ("f", 0.016)]


case(sym("Device", "Update", "QEAA_NM@Z"), "bool", [
    update(s, r, f) for s in (mouse_state(), mouse_state(3), mouse_state(0, -1, 1)) for r in RESULTS for f in (0, 1)]
    + [update(mouse_state(), 0, 0, 0), update(mouse_state(), 0, 0, 1, 0)])
case(sym("Device", "GetInputName", "QEAAPEBGE@Z"), "wstr", [
    (lambda w, i=i, n=n: [mouse(w, device_com(w, names=n), names=old_names), i])
    for i in (*range(14), 255) for n in (0, 4)]
    + [lambda w: [keyboard(w, device_com(w, names=n)), 0x54] for n in range(9)]
    + [(lambda w: [mouse(w, device_com(w)), 1])])
case(sym("Device", "PreCacheInputNames", "QEAAX_K@Z"), "void", [
    (lambda w, n=n: [mouse(w, names=old_names), n]) for n in (0, 1, 13, 256)])
case(sym("Device", "GetInstanceName", "QEBAPEBGXZ"), "wstr", [
    (lambda w, r=r: [base(w, "Device", device_com(w, results={"GetDeviceInfo": r}))]) for r in RESULTS]
    + [lambda w: [base(w, "Device", 0)]])


def nested(depth, style=0x40000000):
    def setup(w):
        h = window(w, style=0x10CF0000)
        for _ in range(depth):
            h = window(w, parent=h, style=style)
        return [h]
    return setup


case(sym("Device", "GetMasterWindow", "KAPEAUHWND__@@PEAU3@@Z"), "ptr", [
    lambda w: [0], *(nested(i) for i in range(4)), nested(2, 0x80000000), nested(1, 0x50000000),
    lambda w: [window(w, style=0x40000000)]])
FIX = ["Button 0", "Button 11 x", "12", "", "no number", "a1b2", "Taste 09 (links) 3", "0", "99999", "x4294967296y"]
FIX += ["".join(rng.choice("ab0189 ") for _ in range(rng.randrange(20))) for _ in range(40)]
case(sym("Device", "FixDirectInputButtonIndex", "IEAAXPEAG_KPEBGJ@Z"), "void", [
    (lambda w, s=s, n=n, size=size: [0, w.alloc(b"\xCD" * 128), size, w.alloc(wide(s)), n])
    for s in FIX for n in (-1, 1, 123) for size in (40, 21)])


# --- DirectInputKeyboard
def random_keys(p=0.02):
    return bytes(rng.choice((0x80, 1, 0x7F)) if rng.random() < p else 0 for _ in range(256))


def one_key(i, v=0x80):
    return bytes(v if j == i else 0 for j in range(256))


KEYS = [bytes(256)] + [one_key(i) for i in (0, 0x0F, 0x1C, 0x9C, 0x1D, 0x9D, 0x2A, 0x36, 0x2B, 0x56, 0x38, 0xB8, 0x3C,
                                            0xFE, 0xFF)] + [random_keys() for _ in range(20)] + [random_keys(0.5)]
KEYS.insert(16, bytes(0x80 if i in (0x0F, 0x3C, shift) else 0 for shift in (0x36,) for i in range(256)))
case(sym("Keyboard", "Setup", "UEAA_NPEAUIDirectInput8W@@@Z"), "bool", setup_inputs(
    lambda w, com: keyboard(w, com, keys=KEYS[-1] + KEYS[-1], names=old_names, valid=0)))
RESET = [(frame, r) for frame in (0, 1) for r in (0, 1)]
case(sym("Keyboard", "ResetState", "UEAAX_N@Z"), "void", [
    (lambda w, f=f, r=r: [keyboard(w, keys=b"\xFF" * 512, frame=f, idle=2.0), r]) for f, r in RESET])
KB_ACQUIRE = [(a, c, h, r1, r2) for a in (0, 1) for c in (0, 1) for h in (0, 1) for r1 in (0, 0x80004005)
              for r2 in (0, HR_PRIO, HR_UNPLUGGED)]


def nested_window(w):
    return nested(1)(w)[0]


case(sym("Keyboard", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), "bool", [
    (lambda w, a=a, c=c, h=h, r=(r1, r2): [
        keyboard(w, device_com(w, results={"SetCooperativeLevel": r[0], "Acquire": r[1]}) if c else 0, acquired=a),
        nested_window(w) if h else 0, 0]) for a, c, h, r1, r2 in KB_ACQUIRE])
case(sym("Keyboard", "UpdateDeviceState", "EEAAJK@Z"), "u32", [
    (lambda w, k=k, f=f, r=r: [keyboard(w, device_com(w, k, {"GetDeviceState": r}), keys=KEYS[-1] + KEYS[-2]), f])
    for k in KEYS for f in (0, 1) for r in (0, HR_LOST)] + [lambda w: [keyboard(w, 0), 0]])
case(sym("Keyboard", "UpdateDeviceIdleState", "EEAAXK@Z"), "void", [
    (lambda w, f=f: [keyboard(w, keys=b"\xFF" * 512), f]) for f in (0, 1)])
PAIRS = [(a, b, f) for a in KEYS for b in (KEYS[0], KEYS[17], KEYS[-1]) for f in (0, 1)]
case(sym("Keyboard", "HasThereBeenAnyKeyInput", "UEAA_NXZ"), "bool", [
    (lambda w, a=a, b=b, f=f: [keyboard(w, keys=a + b, frame=f)]) for a, b, f in PAIRS])
case(sym("Keyboard", "IsIdle", "UEBA_NXZ"), "bool", [
    (lambda w, a=a, b=b, f=f: [keyboard(w, keys=a + b, frame=f)]) for a, b, f in PAIRS])
case(sym("Keyboard", "GetInputValue", "UEAAMEW4FrameIndex@InputDriver@2@@Z"), "float", [
    (lambda w, i=i, fr=fr, f=f: [keyboard(w, keys=KEYS[-1] + KEYS[-2], frame=f), i, fr])
    for i in range(256) for fr, f in ((0, 0), (1, 0), (0, 1), (1, 1))] + [
    (lambda w, i=i: [keyboard(w, keys=b"\x80" * 512), i, 2]) for i in (0, 254, 255)])
case(sym("Keyboard", "_GetInputName", "UEAAPEBGE@Z"), "wstr", [
    (lambda w, i=i, n=n: [keyboard(w, device_com(w, names=n)), i]) for i in (0, 4, 0x53, 0x54, 0xFE, 0xFF)
    for n in range(9)] + [lambda w: [keyboard(w, 0), 4]]
    + [lambda w: [keyboard(w, device_com(w, missing=0xFFFFFFFFFFFFFFFF)), 4]])
KB = lambda i: (lambda w: [keyboard(w), i])
case(sym("Keyboard", "GetInputIndex", "UEAAJW4SpecificInput@2@@Z"), "u32", [KB(i) for i in range(4)])
case(sym("Keyboard", "GetLowLevelInputIndex", "UEAAJE@Z"), "u32", [KB(i) for i in (0, 4, 254, 255)])
case(sym("Keyboard", "GetInputType", "UEAA?AW4InputType@2@E@Z"), "u32", [KB(i) for i in (0, 4, 254, 255)])
case(sym("Keyboard", "GetInputAnalogThreshold", "UEAAME@Z"), "float", [KB(i) for i in (0, 255)])

# --- DirectInputMouse
MICE = [mouse_state(), mouse_state(1), mouse_state(2), mouse_state(0, -2), mouse_state(0, 0, -120),
        *(mouse_state(buttons=one_key(i)[:8]) for i in range(8)), mouse_state(buttons=bytes([0x7F] * 8)),
        *(random_mouse() for _ in range(40))]
case(sym("Mouse", "Setup", "UEAA_NPEAUIDirectInput8W@@@Z"), "bool", setup_inputs(
    lambda w, com: mouse(w, com, names=old_names, valid=0, states=[MICE[-1], MICE[-2]])))
case(sym("Mouse", "ResetState", "UEAAX_N@Z"), "void", [
    (lambda w, f=f, r=r: [mouse(w, states=[b"\xFF" * 20] * 2, frame=f, idle=2.0), r]) for f, r in RESET])


def mouse_acquire(a, c, h, take, ex, clip_win, r1=0, r2=0):
    def setup(w):
        cursor(w, 700, -3)
        com = device_com(w, results={"SetCooperativeLevel": r1, "Acquire": r2}) if c else 0
        win = {0: 0, 1: window(w, 1280, 720), 2: window(w, readable=0), 3: nested_window(w)}[h]
        return [mouse(w, com, acquired=a, exclusive=ex, clip_win=window(w, 640, 480, (5, 6)) if clip_win else 0,
                      win=window(w)), win, take]
    return setup


case(sym("Mouse", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), "bool", [
    mouse_acquire(a, c, h, take, 1, 0) for a in (0, 1) for c in (0, 1) for h in range(4) for take in (0, 1)] + [
    mouse_acquire(0, 1, h, 1, ex, cw, r1, r2) for h in (1, 3) for ex in (0, 1) for cw in (0, 1)
    for r1 in (0, 0x80004005) for r2 in (0, HR_PRIO, HR_UNPLUGGED)])
case(sym("Mouse", "Unacquire", "UEAAXPEAUHWND__@@_N@Z"), "void", [
    (lambda w, a=a, c=c, h=h, k=k: [mouse(w, device_com(w) if c else 0, acquired=a), window(w) if h else 0, k])
    for a, c, h, k in UNACQUIRE])
case(sym("Mouse", "IsMouseCaptured", "UEBA_NXZ"), "bool", [
    (lambda w, a=a: [mouse(w, acquired=a)]) for a in (0, 1)])
case(sym("Mouse", "SetMouseExclusive", "UEAAX_NPEAUHWND__@@@Z"), "void", [
    (lambda w, a=a, e=e, h=h: [mouse(w, acquired=a, win=window(w), clip_win=window(w, 1, 2)), e,
                              window(w, 800, 600, (-7, 9)) if h else 0])
    for a in (0, 1) for e in (0, 1) for h in (0, 1)])


def mouse_update(ex, acquired, win, at=(500, 400), com=1, frame=0, size=(1920, 1080), result=0, clip_win=0, readable=1):
    def setup(w):
        cursor(w, *at)
        return [mouse(w, device_com(w, MICE[-1], {"GetDeviceState": result}) if com else 0, acquired=acquired,
                      win=window(w, *size, readable=readable) if win else 0, exclusive=ex, states=[MICE[-2], MICE[-3]],
                      clip_win=window(w, 640, 480, (5, 6)) if clip_win else 0), frame]
    return setup


case(sym("Mouse", "UpdateDeviceState", "EEAAJK@Z"), "u32", [
    mouse_update(ex, a, wi, com=c, frame=f, clip_win=cw) for ex in (0, 1) for a in (0, 1) for wi in (0, 1)
    for c in (0, 1) for f in (0, 1) for cw in (0, 1)] + [
    mouse_update(0, 1, 1, at=p) for p in [(100, 50), (99, 50), (100, 49), (2019, 1129), (2020, 1129), (2019, 1130),
                                          (-5000, 9000), *((rng.randrange(2200), rng.randrange(1300)) for _ in range(20))]]
    + [mouse_update(0, 1, 1, size=s) for s in ((0, 0), (0, 700), (500, 0), (-1, -1), (3, 7), (16777217, 33554435))]
    + [mouse_update(0, 1, 1, readable=0), mouse_update(1, 1, 1, result=HR_LOST)])
case(sym("Mouse", "UpdateDeviceIdleState", "EEAAXK@Z"), "void", [
    (lambda w, f=f: [mouse(w, states=[b"\xFF" * 20] * 2), f]) for f in (0, 1)])
MOUSE_PAIRS = [(a, b, f) for a in MICE for b in (MICE[0], MICE[5], MICE[-1]) for f in (0, 1)]
case(sym("Mouse", "IsIdle", "UEBA_NXZ"), "bool", [
    (lambda w, a=a, b=b, f=f: [mouse(w, states=[a, b], frame=f)]) for a, b, f in MOUSE_PAIRS])
case(sym("Mouse", "HasThereBeenAnyKeyInput", "UEAA_NXZ"), "bool", [
    (lambda w, a=a, b=b, f=f: [mouse(w, states=[a, b], frame=f)]) for a, b, f in MOUSE_PAIRS])
case(sym("Mouse", "GetInputValue", "UEAAMEW4FrameIndex@InputDriver@2@@Z"), "float", [
    (lambda w, a=a, i=i, fr=fr, f=f, s=s: [mouse(w, states=[a, MICE[-1]], frame=f, pos=(0.25, 0.875), scale=s), i, fr])
    for a in MICE for i in (0, 7, 8, 9, 10, 11, 12, 13, 255) for fr, f, s in ((0, 0, 1.0), (1, 0, 0.3), (1, 1, 1.7))])
case(sym("Mouse", "_GetInputName", "UEAAPEBGE@Z"), "wstr", [
    (lambda w, i=i, n=n: [mouse(w, device_com(w, names=n)), i]) for i in (*range(15), 255) for n in range(9)]
    + [(lambda w, i=i: [mouse(w, 0), i]) for i in (0, 8, 11, 12)]
    + [(lambda w, i=i: [mouse(w, device_com(w, missing=0xFFFFFFFFFFFFFFFF)), i]) for i in (0, 8, 11)])
MS = lambda i: (lambda w: [mouse(w), i])
case(sym("Mouse", "GetInputIndex", "UEAAJW4SpecificInput@2@@Z"), "u32", [MS(i) for i in range(4)])
case(sym("Mouse", "GetLowLevelInputIndex", "UEAAJE@Z"), "u32", [MS(i) for i in (0, 4, 12, 13, 255)])
case(sym("Mouse", "GetInputCount", "UEAAEXZ"), "u8", [MS(0)])
case(sym("Mouse", "GetInputType", "UEAA?AW4InputType@2@E@Z"), "u32", [MS(i) for i in range(16)])
case(sym("Mouse", "GetInputAnalogThreshold", "UEAAME@Z"), "float", [MS(i) for i in range(16)])

# --- DirectInputJoystick
JOYS = [joy_state(), *(joy_state(buttons=one_key(i)[:32]) for i in (0, 31)),
        *(joy_state(hats=[0xFFFF if j != i else 0 for j in range(4)]) for i in range(4)),
        *(random_joy() for _ in range(40))]
FOCUS = "?ms_instance@InputManager@HID@@1PEAV12@EA"


def focus(w, on):
    w.u64(w.va(FOCUS), w.alloc(bytes(0x117) + bytes([on]) + bytes(16)))


case(sym("Joystick", "Setup", "UEAA_NPEAUIDirectInput8W@@@Z"), "bool", setup_inputs(
    lambda w, com: joystick(w, com, names=old_names, valid=0, has=(0, 1) * 4)))
case(sym("Joystick", "ResetState", "UEAAX_N@Z"), "void", [
    (lambda w, f=f, r=r: [joystick(w, states=[b"\xFF" * 80] * 2, frame=f, idle=2.0), r]) for f, r in RESET])
case(sym("Joystick", "Acquire", "UEAA_NPEAUHWND__@@_N@Z"), "bool", [
    (lambda w, a=a, c=c, h=h, r=(r1, r2): [
        joystick(w, device_com(w, results={"SetCooperativeLevel": r[0], "Acquire": r[1]}) if c else 0, acquired=a),
        nested_window(w) if h else 0, 0]) for a, c, h, r1, r2 in KB_ACQUIRE])


def joy_update(on, com, frame, result=0):
    def setup(w):
        focus(w, on)
        return [joystick(w, device_com(w, JOYS[-1], {"GetDeviceState": result}) if com else 0,
                         states=[JOYS[-2], JOYS[-3]]), frame]
    return setup


case(sym("Joystick", "UpdateDeviceState", "EEAAJK@Z"), "u32", [
    joy_update(on, c, f, r) for on in (0, 1) for c in (0, 1) for f in (0, 1) for r in (0, HR_LOST)])
case(sym("Joystick", "UpdateDeviceIdleState", "EEAAXK@Z"), "void", [
    (lambda w, f=f: [joystick(w, states=[b"\xFF" * 80] * 2), f]) for f in (0, 1)])
JOY_PAIRS = [(a, b, f) for a in JOYS for b in (JOYS[0], JOYS[-1]) for f in (0, 1)]
for method in ("IsIdle", "HasThereBeenAnyKeyInput"):
    case(sym("Joystick", method, "UEBA_NXZ" if method == "IsIdle" else "UEAA_NXZ"), "bool", [
        (lambda w, a=a, b=b, f=f: [joystick(w, states=[a, b], frame=f)]) for a, b, f in JOY_PAIRS])
FLAGS = [(1, 1, 0, 0), (0, 0, 0, 0), (0, 0, 1, 1), (1, 0, 1, 0)]
case(sym("Joystick", "GetInputValue", "UEAAMEW4FrameIndex@InputDriver@2@@Z"), "float", [
    (lambda w, a=a, i=i, fl=fl, f=f: [joystick(w, states=[a, JOYS[1]], frame=f, flags=fl), i, f])
    for a in JOYS for i in (0, 31, *range(32, 58), 255) for fl, f in (((1, 1, 0, 0), 0), (rng.choice(FLAGS), 1))]
    + [(lambda w, i=i: [joystick(w, states=[JOYS[-1]] * 2, has=[j != i - 48 for j in range(8)]), i, 0])
       for i in range(48, 56)])
JN = [(i, n) for i in (*range(0, 0x3A), 255) for n in (0, 2, 7)]
case(sym("Joystick", "_GetInputName", "UEAAPEBGE@Z"), "wstr", [
    (lambda w, i=i, n=n: [joystick(w, device_com(w, names=n)), i]) for i, n in JN]
    + [lambda w: [joystick(w, 0), 0], lambda w: [joystick(w, device_com(w, missing=0xFFFFFFFFFFFFFFFF)), 0]])
JS = lambda i: (lambda w: [joystick(w), i])
case(sym("Joystick", "GetInputIndex", "UEAAJW4SpecificInput@2@@Z"), "u32", [JS(i) for i in range(4)])
case(sym("Joystick", "GetLowLevelInputIndex", "UEAAJE@Z"), "u32", [JS(i) for i in (0, 0x37, 0x38, 255)])
case(sym("Joystick", "GetInputCount", "UEAAEXZ"), "u8", [JS(0)])
case(sym("Joystick", "GetInputType", "UEAA?AW4InputType@2@E@Z"), "u32", [
    (lambda w, i=i, fl=fl, a=a: [joystick(w, states=[a, a], flags=fl), i])
    for i in (0, 0x2F, 0x30, 0x31, 0x32, 0x37, 0x38, 255) for fl in FLAGS for a in (JOYS[0], JOYS[-1])])
case(sym("Joystick", "GetInputAnalogThreshold", "UEAAME@Z"), "float", [JS(i) for i in (0, 255)])

# --- DirectInputGameController
MAP_360 = struct.pack("<I20H", 3, 32, 34, 35, 33, 7, 6, 8, 9, 4, 5, 0, 1, 2, 3, 0x834, 0x934, 50, 51, 53, 54)
MAP_X = struct.pack("<I20H", 4, 0x30, 0x131, *range(12), 0x235, 0x1036, 0x130, 0x31, 0x432, 0x1F33)
INDEX = "?m_NextGameControllerIndex@DirectInputGameController@HID@@0FA"


def pad(w, mapping=MAP_360, **kw):
    return joystick(w, kind="GameController", mapping=mapping, **kw)


def new_pad(mapping, index):
    def setup(w):
        w.u16(w.va(INDEX), index)
        return [raw(0x920)(w), mapping, GUIDS[0], GUIDS[1], 0x15]
    return setup


case("??0DirectInputGameController@HID@@QEAA@AEBUXbox360GamepadMapping@01@AEBVGUID@1@1E@Z", "ptr", [
    new_pad(m, i) for m in (MAP_360, MAP_X, MAP_X[:4] + MAP_X[8:] + MAP_X[4:8]) for i in (4, 6, 7, 8, 0xFFFF, 0x8000)])
PAD = lambda i, m=MAP_360: (lambda w: [pad(w, m), i])
GC = "GameController"
case(sym(GC, "GetSpecificType", "UEBA?AW4DeviceSpecificType@2@XZ"), "u32", [PAD(0), PAD(0, MAP_X)])
case(sym(GC, "GetInputValue", "UEAAMEW4FrameIndex@InputDriver@2@@Z"), "float", [
    (lambda w, a=a, m=m, i=i, f=f: [pad(w, m, states=[a, JOYS[-2]]), i, f])
    for a in JOYS for m in (MAP_360, MAP_X) for i, f in [(rng.randrange(20), 0) for _ in range(5)]
    + [(14, 0), (15, 0), (16, 1), (18, 0), (19, 0), (20, 0), (255, 0)]])
case(sym(GC, "_GetInputName", "UEAAPEBGE@Z"), "wstr", [PAD(i, m) for i in (*range(22), 255) for m in (MAP_360, MAP_X)])
case(sym(GC, "GetInputIndex", "UEAAJW4SpecificInput@2@@Z"), "u32", [PAD(i) for i in range(4)])
case(sym(GC, "GetLowLevelInputIndex", "UEAAJE@Z"), "u32", [PAD(i, m) for i in range(22) for m in (MAP_360, MAP_X)])
case(sym(GC, "GetInputCount", "UEAAEXZ"), "u8", [PAD(0)])
case(sym(GC, "GetInputType", "UEAA?AW4InputType@2@E@Z"), "u32", [PAD(i) for i in range(22)])


# --- DirectInputDriver, over stand-ins for the devices
def soft(w, valid=1, com=1, notified=1, answers=None, second=None, acquired=1, real=None):
    """A device whose methods are recorded. `answers`: {vtable offset: result}, a float for the float ones; `second`:
    GetInputValue's for the previous frame."""
    vtable = w.alloc(b"".join(struct.pack("<Q", SOFT + 8 * i) for i in range(21)))
    d = bytearray(0xC00)
    struct.pack_into("<Q", d, 0, vtable)
    d[0x808:0x828] = bytes(rng2.randrange(256) for _ in range(32))
    struct.pack_into("<QIfI3B", d, 0x828, device_com(w) if com else 0, 1, 2.5, 1, valid, notified, acquired)
    for o, v in (answers or {}).items():
        struct.pack_into("<f" if isinstance(v, float) else "<Q", d, 0x900 + o, v)
    struct.pack_into("<f", d, 0x900 + 0x48 + 0x200, second if second is not None else 0.0)
    return w.alloc(bytes(d))


rng2 = random.Random(1)
LOCKS = {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": lambda r: r.m.calls.append(("Lock", r.arg(0))),
         "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": lambda r: r.m.calls.append(("Unlock", r.arg(0)))}


def driver(w, devices, found=None, count=None, connected=0, di=1, win=0, taken=0, scan=(0, 0), enumerated=0):
    rng2.seed(1)
    d = bytearray(0x8A0)
    n = len(devices)
    struct.pack_into("<QQ", d, 0, w.va("??_7DirectInputDriver@HID@@6B@"), direct_input(w) if di else 0)
    for i, make in enumerate(devices):
        struct.pack_into("<Q", d, 0x10 + 8 * i, make(w) if callable(make) else make)
    struct.pack_into("<QBxHHH", d, 0x810, win, taken, n if found is None else found, n if count is None else count,
                     connected)
    struct.pack_into("<QQH", d, 0x850, *scan, enumerated)
    return w.alloc(bytes(d))


def dev(**kw):
    return lambda w: soft(w, **kw)


def driver_case(method, tail, ret, inputs, **kw):
    case(sym("Driver", method, tail), ret, inputs, fakes={**LOCKS, **kw.pop("fakes", {})}, **kw)


def by_id(answer, *args, offset, ids=(0, 1, 2, 3, 4, 5, 0x10001, 0xFFFFFFFF)):
    """Every way of finding a device or none by its id."""
    return [(lambda w, i=i: [driver(w, [dev(answers={offset: answer}), 0, dev(valid=0), dev(com=0, answers={}),
                                        dev(answers={offset: answer})], count=4 if i == 5 else 5), i, *args])
            for i in ids] + [lambda w: [driver(w, [dev(answers={offset: answer})]), 1, *args]]


driver_case("GetDeviceCount", "UEBAGXZ", "u16", [(lambda w, n=n: [driver(w, [], connected=n)]) for n in (0, 3, 256)])
driver_case("GetDeviceType", "UEBA?AW4DeviceType@2@K@Z", "u32", by_id(3, offset=0x18))
driver_case("GetDeviceSubType", "UEBA?AW4DeviceSubType@2@K@Z", "u32", by_id(4, offset=0x20))
driver_case("GetDeviceSpecificType", "UEBA?AW4DeviceSpecificType@2@K@Z", "u32", by_id(5, offset=0x28))
driver_case("GetDeviceGUID", "UEBAAEBVGUID@2@K@Z", "ptr", by_id(0, offset=0))
driver_case("GetDeviceProductGUID", "UEBAAEBVGUID@2@K@Z", "ptr", by_id(0, offset=0))
driver_case("GetDeviceName", "UEBAPEBGK@Z", "wstr", by_id(0, offset=0))
driver_case("GetDeviceIdleTime", "UEBAMK@Z", "float", by_id(0, offset=0))
driver_case("GetInputCount", "UEAAEK@Z", "u8", by_id(13, offset=0x58))
driver_case("GetInputType", "UEAA?AW4InputType@2@KE@Z", "u32", by_id(2, 7, offset=0x60))
driver_case("GetInputValue", "UEAAMKE@Z", "float", by_id(0.75, 7, offset=0x48))
driver_case("GetInputIndex", "UEAAJKW4SpecificInput@2@@Z", "u32", by_id(9, 2, offset=0x68))
driver_case("GetLowLevelInputIndex", "UEAAJKE@Z", "u32", by_id(9, 200, offset=0x70))
driver_case("IsGameController", "UEBA_NK@Z", "bool", by_id(0, offset=0))
driver_case("ClearDeviceInput", "UEAAXK@Z", "void", by_id(0, offset=0))
driver_case("GetInputName", "UEAAPEBGKE@Z", "wstr", [
    (lambda w, i=i: [driver(w, [lambda w: mouse(w, device_com(w)), 0, lambda w: mouse(w, valid=0)]), i, 2])
    for i in range(5)])
driver_case("GetAllDeviceIds", "UEBAXAEAV?$ndVector@KVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@Z", "void", [
    (lambda w, d=d: [driver(w, d), w.vector([struct.pack("<I", 77)])])
    for d in ([], [dev()], [dev(), 0, dev(valid=0), dev(com=0), dev(), dev()])])
VALUES = [0.0, 0.65, -0.65, 0.6499999, -0.6499999, 1.0, -1.0, 20.0, -20.0, 0.1]
driver_case("IsButtonDown", "UEAA_NKEW4TestMode@InputDriver@2@W4FrameIndex@42@@Z", "bool", [
    (lambda w, v=v, t=t, m=m, f=f: [driver(w, [dev(answers={0x48: v, 0x78: t}, second=-v)]), 1, 8, m, f])
    for v in VALUES for t in (0.65, 20.0) for m in range(4) for f in (0, 1)]
    + [(lambda w, m=m: [driver(w, [0, dev(valid=0)]), i, 8, m, 0]) for m in range(4) for i in (1, 2, 3)])
driver_case("ScanDevices", "UEAAXXZ", "void", [
    (lambda w, s=s: [driver(w, [], scan=s)]) for s in ((0, 0), (5, 0), (5, 6), (0, 6))],
    fakes={"?EnumerateDevices@DirectInputDriver@HID@@AEAAXXZ": lambda r: r.m.calls.append(("Enumerate", r.arg(0)))})
driver_case("AcquireDevices", "UEAAXPEAX@Z", "void", [
    lambda w: [driver(w, [], win=5), 0], lambda w: [driver(w, [], win=5), window(w)],
    lambda w: [driver(w, [], win=5), window(w, readable=0)]])
driver_case("AcquireMouse", "UEAAXXZ", "void", [lambda w: [driver(w, [])]])
ROWS = [[], [dev(answers={0x18: 3})], [dev(answers={0x18: 4}), 0, dev(answers={0x18: 2}), dev(valid=0)]]
for method in ("UnacquireDevices", "UnacquireMouse"):
    driver_case(method, "UEAAXXZ", "void", [
        (lambda w, d=d: [driver(w, d, win=window(w), taken=1)]) for d in ROWS])
driver_case("IsMouseCaptured", "UEBA_NXZ", "bool", [
    (lambda w, d=d: [driver(w, d)]) for d in (
        [], [dev()], [0, dev(), dev(valid=0, answers={0x80: 1}), dev()], [dev(answers={0x80: 1}), dev()])])
driver_case("SetMouseExclusive", "UEAAX_NPEAX@Z", "void", [
    (lambda w, d=d, e=e: [driver(w, d), e, window(w)]) for d in ROWS for e in (0, 1)])
driver_case("HasThereBeenAnyKeyInput", "UEAA_NXZ", "bool", [
    (lambda w, d=d: [driver(w, d, count=0)]) for d in (
        [], [dev()], [dev(), dev(valid=0, answers={0x90: 1}), dev()], [dev(answers={0x90: 1}), dev()])])
driver_case("ReleaseDevices", "AEAAXXZ", "void", [(lambda w, d=d: [driver(w, d)]) for d in ROWS])


def enumerate_two(r):
    r.m.calls.append(("Enumerate", r.arg(0), r.read(r.arg(0) + 0x81A, 2), r.read(r.arg(0) + 0x860, 2)))
    r.write(r.arg(0) + 0x81A, b"\2\0")


ENUMERATE = {"?EnumerateDevices@DirectInputDriver@HID@@AEAAXXZ": enumerate_two}
driver_case("OnDisconnectDevice", "AEAAXXZ", "void", [
    (lambda w, d=d: [driver(w, d, enumerated=9)]) for d in ROWS], fakes=ENUMERATE)


def handler(w, owner):
    vtable = w.alloc(struct.pack("<QQQ", SOFT + 0x200, SOFT + 0x208, SOFT + 0x210))
    return w.alloc(struct.pack("<QQ", vtable, owner))


def notified(name):
    def fn(r):  # with the driver's device count at that moment
        r.m.calls.append((name, r.arg(1) & 0xFFFFFFFF, r.arg(2), r.read(r.m.u64(r.arg(0) + 8) + 0x81E, 2)))
    return fn


HANDLER = {SOFT + 0x208: notified("Disconnected"), SOFT + 0x210: notified("Connected")}


def real_mouse(result=0, **kw):
    return lambda w: mouse(w, device_com(w, MICE[-1], {"GetDeviceState": result}), win=window(w), **kw)


def driver_update(devices, **kw):
    def setup(w):
        cursor(w, 300, 300)
        client(w)
        d = driver(w, devices, win=window(w), connected=7, count=1, **kw)
        return [d, ("f", 0.0166), handler(w, d)]
    return setup


driver_case("Update", "UEAAXMPEAVEventHandler@2@@Z", "void", [
    driver_update([real_mouse()], di=0), driver_update([]), driver_update([real_mouse()]),
    driver_update([real_mouse(notified=1), 0, real_mouse(valid=0), dev(answers={0x30: 0}), dev(notified=0)], taken=1),
    driver_update([dev(answers={0x30: 0x100}), real_mouse()]), driver_update([dev(answers={0x30: 0x200}), real_mouse()]),
    driver_update([dev(answers={0x30: 1, 0x40: 1})], taken=1), driver_update([dev(answers={0x30: 1, 0x40: 0})]),
    driver_update([dev(answers={0x30: 1}, acquired=0), real_mouse()], taken=1),
    *(driver_update([real_mouse(), real_mouse(r), real_mouse()], taken=1) for r in RESULTS)],
    fakes={**ENUMERATE, **HANDLER})


def instance(kind, guid=0):
    return struct.pack("<I16s16sI", 0x44C, GUIDS[guid], GUIDS[1] if guid != 3 else
                       bytes.fromhex("4c05c405000000000000504944564944"), kind).ljust(0x44C, b"\0")


def enum(kind, guid=0, devices=(), enumerated=None, xinput=0, fail=0):
    def setup(w):
        client(w, fail)
        d = driver(w, list(devices), enumerated=len(devices) if enumerated is None else enumerated)
        w.u8(d + 0x868, xinput)
        return [d, instance(kind, guid)]
    return setup


def same_guid(guid, **kw):
    def make(w):
        d = soft(w, **kw)
        w.write(d + 0x808, GUIDS[guid])
        return d
    return make


def is_xinput(r):
    r.m.calls.append(("IsXInputDevice", r.read(r.arg(1), 16)))
    return r.read(r.arg(0) + 0x868, 1)[0]


def create_joystick(r):
    r.m.calls.append(("CreateJoystickDevice", r.read(r.arg(1), 16), r.read(r.arg(2), 16), r.arg(3) & 0xFF))
    return 0


SOFT_JOYSTICK = {"?IsXInputDevice@DirectInputDriver@HID@@AEAA_NAEBU_GUID@@@Z": is_xinput,
                 "?CreateJoystickDevice@DirectInputDriver@HID@@AEAAPEAVDirectInputDevice@2@AEBVGUID@2@0E@Z": create_joystick}
driver_case("EnumDevicesCallback", "AEAAHPEBUDIDEVICEINSTANCEW@@@Z", "u32", [
    lambda w: [driver(w, []), 0], *(enum(k) for k in range(0x10, 0x1F)), *(enum(k, xinput=1) for k in range(0x11, 0x1D)),
    enum(0x115), enum(0x15, 3), enum(0x12, 3), enum(0x13, 2, [dev(), dev()]), enum(0x12, 2, [dev(), same_guid(2)]),
    enum(0x12, 2, [same_guid(2, valid=0), dev()]), enum(0x12, 2, [same_guid(2, com=0)]), enum(0x12, enumerated=256),
    enum(0x12, fail=0x898), enum(0x13, fail=0xA40)], fakes=SOFT_JOYSTICK)


def enum_devices(r):  # finds three devices; seen are the counts and the paths at that moment
    r.m.calls.append(("EnumDevices", r.arg(1) & 0xFFFFFFFF, r.m.canon(r.arg(2)), r.m.u64(r.mu.reg_read(X86_RSP) + 0x28)
                      & 0xFFFFFFFF, r.read(r.arg(3) + 0x868, 0x28), r.read(r.arg(3) + 0x898, 8)))
    r.write(r.arg(3) + 0x860, b"\3\0")
    return 0


TREE = {"?Init@SacRBTreeBase@Gear@@IEAAXXZ": lambda r: r.m.calls.append(("Init", r.arg(0))),
        0x181163470: lambda r: r.m.calls.append(("InternalClear", r.arg(0), r.arg(1)))}


def enumerating(di):
    def setup(w):
        d = driver(w, [], di=di, enumerated=1)
        w.write(d + 0x868, struct.pack("<QQQ", 1, 2, 0x4444))
        w.write(d + 0x898, struct.pack("<II", 5, 6))
        return [d]
    return setup


driver_case("EnumerateDevices", "AEAAXXZ", "void", [enumerating(0), enumerating(1)],
            fakes={**TREE, DIRECT_INPUT + 0x20: enum_devices})
PATHS = ["\\\\?\\HID#VID_045E&PID_028E&IG_00#7&1", "\\\\?\\hid#vid_045e&pid_028e#7", "", "\\\\?\\hid#vid_045e&pid_028e&ig_05",
         "\\\\?\\hid#vid_045e&pid_028e&ig_1", "\\\\?\\hid#vid_145e&pid_028e&ig_00"]


def get_property(r):
    size = struct.unpack("<I", r.read(r.arg(2), 4))[0]
    r.m.calls.append(("GetProperty", r.arg(1), r.read(r.arg(2), 16)))
    path = r.m.u64(r.arg(0) + 8)
    r.write(r.arg(2) + 16, r.read(path, 4) if r.arg(1) == 24 else b"g" * 16 + r.read(path + 8, size - 32))
    return 0


def insert(r):
    r.m.calls.append(("InsertUnique", r.arg(0), r.m.wstr(r.m.u64(r.arg(2)) + 0x18) if r.m.u64(r.arg(2)) else None))
    r.write(r.arg(1), bytes(16))
    return r.arg(1)


def lower(r):
    r.m.calls.append(("_wcslwr_s", r.arg(1)))
    r.write(r.arg(0), wide(r.m.wstr(r.arg(0)).lower()))
    return 0


def swprintf_s(r):
    text = r.m.wstr(r.arg(1)).replace("%04x", "{:04x}").format(r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFFFFFFFF)
    r.write(r.arg(0), wide(text))
    return len(text)


def wcsncmp(r):
    a, b, n = r.m.wstr(r.arg(0)), r.m.wstr(r.arg(1)), r.arg(2)
    return 0 if a[:n] == b[:n] else 1


def with_path(path, fail=0):
    def setup(w):
        vtable = w.alloc(b"".join(struct.pack("<Q", COM + 8 * i) for i in range(len(SLOTS))))
        com = w.alloc(struct.pack("<QQ", vtable, w.alloc(struct.pack("<Q", 0x028E045E) + wide(path).ljust(520, b"\0"))))
        d = driver(w, [])
        w.u64(d + 8, direct_input(w, fail, com))
        return [d, GUIDS[1]]
    return setup


driver_case("IsXInputDevice", "AEAA_NAEBU_GUID@@@Z", "bool", [with_path(p) for p in PATHS] + [with_path(PATHS[0], 0x80004005)],
            fakes={COM + 0x28: get_property, 0x1800B3CC0: insert, 0x1800985C0: swprintf_s})
CASES[-1]["imports"] = {**IMPORTS, "_wcslwr_s": lower, "wcsncmp": wcsncmp}
case(sym("Driver", "EnumDevicesCallback", "CAHPEBUDIDEVICEINSTANCEW@@PEAX@Z"), "u32", [
    lambda w: [instance(0x19), 0], lambda w: [0, driver(w, [])], lambda w: [instance(0x19), driver(w, [])]],
    fakes=SOFT_JOYSTICK)

# --- the inline ones
MAKE = {"Device": lambda w, **k: base(w, "Device", device_com(w), **k), "Keyboard": keyboard, "Mouse": mouse,
        "Joystick": joystick, GC: pad}


def deleted(make, flags):
    def setup(w):
        client(w)
        return [make(w, names=[(3, "x")]), flags]
    return setup


for kind, make in list(MAKE.items())[1:]:  # an abstract class is never deleted as itself: ours is a trap
    case(f"??_GDirectInput{kind}@HID@@UEAAPEAXI@Z", "ptr", [deleted(make, f) for f in (0, 1)])
for kind in ("Keyboard", "Mouse", "Joystick"):
    for method, tail in (("GetType", "UEBA?AW4DeviceType@2@XZ"), ("GetSpecificType", "UEBA?AW4DeviceSpecificType@2@XZ")):
        case(sym(kind, method, tail), "u32", [lambda w, make=MAKE[kind]: [make(w)]])
case(sym("Keyboard", "GetInputCount", "UEAAEXZ"), "u8", [KB(0)])
case(sym("Device", "SetMouseExclusive", "UEAAX_NPEAUHWND__@@@Z"), "void", [lambda w: [keyboard(w, acquired=1), 1, window(w)]])

DATA = [{"name": "m_USBKeyToDInputKey", "size": 256}]
