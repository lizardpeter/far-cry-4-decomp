"""code/engineservices/input/hid: HID::InputManager and HID::InputMapper, over stand-ins for the drivers and controls"""
import random
import struct

rng = random.Random(11)
DRIVER, CONTROL = 0x5FF100, 0x5FF400  # the stand-ins' methods, on the harness's sentinel page
MANAGER, MAPPER = "@InputManager@HID@@", "@InputMapper@HID@@"
DRIVER_SLOTS = {0x10: "Update", 0x18: "GetDeviceCount", 0x28: "GetDeviceType", 0x30: "GetDeviceSubType",
                0x38: "GetDeviceSpecificType", 0x58: "GetDeviceIdleTime", 0x90: "IsButtonDown", 0xB0: "SetDeadzone",
                0xC0: "AcquireDevices", 0xC8: "AcquireMouse", 0xD8: "UnacquireMouse", 0x110: "UpdateRumble",
                0x118: "SwitchOffRumble", 0x120: "SwitchOnRumble", 0x128: "HasThereBeenAnyKeyInput"}
WIDTHS = {0x28: [4], 0x30: [4], 0x38: [4], 0x58: [4], 0x90: [4, 1, 4, 4], 0xB0: [8, 4], 0xC0: [8], 0x118: [4],
          0x120: [4]}
CONTROL_SLOTS = {0x40: "GetControlIdleTime", 0x48: "GetControlValue", 0x50: "IsControlDown", 0x58: "IsControlPressed",
                 0x60: "IsControlReleased", 0x68: "IsSignalTriggered"}


def driver_call(offset):
    def fn(r):
        this = r.arg(0)
        args = [r.arg(i + 1) & ((1 << 8 * n) - 1) for i, n in enumerate(WIDTHS.get(offset, []))]
        if offset == 0x10:  # with the state the manager is in at that moment
            args = [r.f32(1), r.arg(2), r.read(r.arg(2) + 0x100, 0x20)]
        r.m.calls.append((DRIVER_SLOTS[offset], this, *args))
        if offset == 0x58:
            return ("f", struct.unpack("<f", r.read(this + 0x210, 4))[0])
        if offset == 0x90:  # bit 0: down in this frame, bit 1: in the one before
            return r.m.u64(this + 8 + offset) >> args[3] & 1
        return r.m.u64(this + 8 + offset)
    return fn


def control_call(offset):
    def fn(r):
        r.m.calls.append((CONTROL_SLOTS[offset], r.arg(0)))
        if offset <= 0x48:
            return ("f", struct.unpack("<f", r.read(r.arg(0) + offset, 4))[0])
        return r.m.u64(r.arg(0) + 8)
    return fn


FAKES = {DRIVER + o: driver_call(o) for o in DRIVER_SLOTS} | {CONTROL + o: control_call(o) for o in CONTROL_SLOTS}


def driver(w, answers=None, idle=1.5):
    vtable = w.alloc(b"".join(struct.pack("<Q", DRIVER + 8 * i) for i in range(0x27)))
    d = bytearray(0x220)
    struct.pack_into("<Q", d, 0, vtable)
    for o, v in (answers or {}).items():
        struct.pack_into("<Q", d, 8 + o, v)
    struct.pack_into("<f", d, 0x210, idle)
    return w.alloc(bytes(d))


def manager_bytes(w, drivers=(), chars=(), time=0.0, idle=0.5, acquire=0, focus=0, last=(0xFFFFFFFF, 0xFFFFFFFF),
                  vtable="??_7InputManager@HID@@6B@"):
    d = bytearray(0x120)
    struct.pack_into("<Q", d, 0, w.va(vtable))
    d[0x68:0x78] = w.vector([struct.pack("<Q", x) for x in drivers])
    struct.pack_into("<Q", d, 0x78, len(chars))
    d[0x80:0x80 + 2 * len(chars)] = b"".join(struct.pack("<H", c) for c in chars)
    struct.pack_into("<dfiiHBB", d, 0x100, time, idle, acquire, 0, 9, focus, 0)
    struct.pack_into("<II", d, 0x118, *last)
    return bytes(d)


def manager(w, **kw):
    return w.alloc(manager_bytes(w, **kw))


CASES = []


def case(name, ret, inputs, **kw):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "fakes": FAKES, **kw})


def handle(driver_index, device):
    return struct.pack("<II", driver_index, device)


def three(w, answers=None, **kw):
    return manager(w, drivers=[driver(w), driver(w, answers), 0], **kw)


INSTANCE = {MANAGER: "?ms_instance@InputManager@HID@@1PEAV12@EA", MAPPER: "?m_Instance@InputMapper@HID@@0PEAV12@EA"}


def instance(cls):
    def setup(w):
        w.u64(w.va(INSTANCE[cls]), 0x1234567890)
        return []
    return setup


case(f"?GetInstance{MANAGER}SAPEAV12@XZ", "u64", [instance(MANAGER)])
case(f"?GetInstance{MAPPER}SAPEAV12@XZ", "u64", [instance(MAPPER)])
case(f"?Update{MANAGER}UEAAXM@Z", "void", [
    (lambda w, c=c, f=f, t=t: [manager(w, drivers=[driver(w, {0x18: n}) for n in c], focus=f, time=1e6, idle=2.5),
                               ("f", t)])
    for c in ([], [0], [1], [0, 2], [3, 0, 0x10000]) for f in (0, 1) for t in (0.0, 0.0166, 0.001)])
for name in ("DeviceConnectedNotification", "DeviceDisconnectedNotification"):
    case(f"?{name}{MANAGER}MEAAXKPEAVInputDriver@2@@Z", "void", [lambda w: [manager(w), 1, 0]])
HANDLES = [(0, 1), (1, 5), (2, 1), (3, 1), (0xFFFFFFFF, 0xFFFFFFFF), (0x10001, 5)]
for name, offset, enum in (("GetDeviceType", 0x28, "DeviceType"), ("GetDeviceSubType", 0x30, "DeviceSubType"),
                           ("GetDeviceSpecificType", 0x38, "DeviceSpecificType")):
    case(f"?{name}{MANAGER}QEBA?AW4{enum}@2@VCInputDeviceHandle@2@@Z", "u32", [
        (lambda w, h=h, o=offset: [three(w, {o: 3}), handle(*h)]) for h in HANDLES])
case(f"?GetDeviceIdleTime{MANAGER}QEBAMXZ", "float", [(lambda w, h=h: [three(w, last=h)]) for h in HANDLES])
for name in ("IsButtonDown", "IsButtonPressed", "IsButtonReleased"):
    case(f"?{name}{MANAGER}QEAA_NVCInputDeviceHandle@2@EW4TestMode@InputDriver@2@@Z", "bool", [
        (lambda w, h=h, d=d, la=la: [three(w, {0x90: d}, last=la), handle(*h), 9, 2])
        for h in HANDLES[1:5] for d in range(4) for la in ((1, 5), (0, 1), (1, 6))])
case(f"?UpdateLastUsedDeviceHandle{MANAGER}QEAAXVCInputDeviceHandle@2@@Z", "void", [
    (lambda w, h=h, la=la: [three(w, last=la), handle(*h)]) for h in ((0, 1), (1, 1), (1, 2), (0x10001, 2))
    for la in ((0, 1), (1, 1), (1, 2), (0x10000, 1))])
case(f"?SetDeadzone{MANAGER}QEAAXPEAMJVCInputDeviceHandle@2@@Z", "void", [
    (lambda w, h=h: [three(w), 0x5000, 4, handle(*h)]) for h in HANDLES])
DRIVERS = [lambda w: [], lambda w: [driver(w)], lambda w: [driver(w), driver(w, {0x128: 1}), driver(w)]]
case(f"?AcquireDevices{MANAGER}QEAAXPEAX@Z", "void", [
    (lambda w, d=d: [manager(w, drivers=d(w)), 0x7000]) for d in DRIVERS])
for name in ("AcquireMouse", "UnacquireMouse"):
    case(f"?{name}{MANAGER}QEAA_NXZ", "bool", [
        (lambda w, d=d, n=n: [manager(w, drivers=d(w), acquire=n)]) for d in DRIVERS for n in (-1, 0, 1, 2)])
case(f"?HasThereBeenAnyKeyInput{MANAGER}QEAA_NXZ", "bool", [
    (lambda w, d=d: [manager(w, drivers=d(w))]) for d in DRIVERS])
CHARS = [[], [65], list(range(65, 128)), list(range(65, 129))]
case(f"?AddKeyboardCharacter{MANAGER}QEAAXG@Z", "void", [
    (lambda w, c=c, x=x: [manager(w, chars=c), x]) for c in CHARS for x in (*range(0x22), 0x7F, 0x20AC, 0xFFFF)])
case(f"?GetKeyboardCharacters{MANAGER}UEAAPEBGXZ", "wstr", [(lambda w, c=c: [manager(w, chars=c)]) for c in CHARS])
case(f"?GetLastUsedDeviceHandle{MANAGER}QEBAAEBVCInputDeviceHandle@2@XZ", "ptr", [lambda w: [manager(w)]])


# --- InputMapper
def control(w, has=1, idle=0.25, value=-0.75, down=1, time=0.5, kept=(3.0, 4.0, 0, 0, 0), dirty=1):
    """A ControlWrapper: `kept` are the answers of the last time it was asked"""
    vtable = w.alloc(b"".join(struct.pack("<Q", CONTROL + 8 * i) for i in range(14)))
    inner = bytearray(0x50)
    struct.pack_into("<QQ", inner, 0, vtable, down)
    struct.pack_into("<f4xf", inner, 0x40, idle, value)
    d = struct.pack("<QQQI4xdff3BB6B", 0, 0, w.alloc(bytes(inner)) if has else 0, 0, time, *kept, 1, *[dirty] * 5, 0)
    return w.alloc(d.ljust(0x40, b"\0"))


def mapper(w, controls=(), now=10.0, lock=(), unlock=(), state=0, owners=(), chars=()):
    d = bytearray(manager_bytes(w, vtable="??_7InputMapper@HID@@6B@", chars=chars).ljust(0x2C0, b"\0"))
    d[0x128:0x138] = w.vector([struct.pack("<Q", c) for c in controls])
    struct.pack_into("<d", d, 0x138, now)
    struct.pack_into("<9d", d, 0x140, *(list(lock) + [0.0] * 9)[:9])
    struct.pack_into("<9d", d, 0x188, *(list(unlock) + [0.0] * 9)[:9])
    for i, n in enumerate(owners):
        struct.pack_into("<I", d, 0x1D8 + 16 * i, n)
    struct.pack_into("<I", d, 0x260, state)
    return w.alloc(bytes(d))


OF = "W4ClientType@2@"
CONTROLS = [dict(), dict(has=0), dict(dirty=0, kept=(7.0, 8.0, 1, 1, 1)), dict(down=0, kept=(1.0, 2.0, 1, 1, 1)),
            dict(time=-1.0, down=0), dict(has=0, kept=(1.0, 2.0, 1, 1, 1))]
BY_HANDLE = [(lambda w, c=c, h=h: [mapper(w, [control(w), control(w, **c)]), h]) for c in CONTROLS for h in (1, 2, 0)]
LOCKS = [(s, c) for s in (0, 1, 2, 6, 0x40, 0x100, 0x180) for c in (0, 1, 2, 6, 7, 8, 9, 0xFFFFFFFF)]
BY_CLIENT = [(lambda w, c=c, s=s, cl=cl: [mapper(w, [control(w), control(w, **c)], state=s), cl, 1])
             for c in CONTROLS[:4] for s, cl in LOCKS] + [
    (lambda w, c=c: [mapper(w, [control(w), control(w, **c)]), 8, h]) for c in CONTROLS for h in (1, 2)]
for name, tail, ret in (("GetControlValue", "M", "float"), ("IsControlDown", "_N", "bool"),
                        ("IsControlPressed", "_N", "bool"), ("IsControlReleased", "_N", "bool")):
    case(f"?{name}{MAPPER}AEAA{tail}K@Z", ret, BY_HANDLE)
    case(f"?{name}{MAPPER}QEAA{tail}{OF}K@Z", ret, BY_CLIENT)
CASES[-1] = {**CASES[-1], "inputs": BY_CLIENT + [
    (lambda w, t=t, lo=lo, un=un, cl=cl: [mapper(w, [control(w, time=t, down=0), control(w)], lock=[lo] * 9,
                                                 unlock=[un] * 9), cl, 0])
    for t in (0.0, 0.5, 2.0, 2.0000001, 3.0, -0.1) for lo in (0.0, 8.0, 9.5) for un in (0.0, 8.0, 9.5) for cl in (0, 8)]}
case(f"?GetControlTimeSinceLastPressed{MAPPER}AEAANK@Z", "double", BY_HANDLE)
case(f"?GetControlIdleTime{MAPPER}QEAAMK@Z", "float", BY_HANDLE)
case(f"?GetControl{MAPPER}QEBAPEAVAbstractInput@Controls@2@K@Z", "ptr", BY_HANDLE)
case(f"?IsSignalTriggered{MAPPER}QEBA_N{OF}K@Z", "bool", BY_CLIENT)
case(f"?DevicesAvailableTo{MAPPER}QEBA_N{OF}@Z", "bool", [
    (lambda w, s=s, c=c: [mapper(w, state=s), c]) for s, c in LOCKS])
case(f"?GetLockCount{MAPPER}QEBAJ{OF}@Z", "u32", [
    (lambda w, c=c: [mapper(w, owners=range(3, 12)), c]) for c in (*range(10), 0xFFFFFFFF)])
case(f"?GetClientTypeLockOwnersList{MAPPER}QEBAAEBV?$ndVector@USLockInfo@InputMapper@HID@@VNoLock@@U?$ndVectorTracker@"
     f"$0CA@$04$0BK@@@$0A@@@{OF}@Z", "ptr", [(lambda w, c=c: [mapper(w), c]) for c in (*range(10), 0xFFFFFFFF)])
case(f"?ClearInput{MAPPER}UEAAXXZ", "void", [lambda w: [mapper(w, unlock=range(9), chars=CHARS[2])]])
for name in ("UpdateLockTime", "UpdateUnlockTime"):
    case(f"?{name}{MAPPER}AEAAX{OF}@Z", "void", [
        (lambda w, c=c: [mapper(w, lock=range(9), unlock=range(9)), c]) for c in (*range(9), 0xFFFFFFFF)])
