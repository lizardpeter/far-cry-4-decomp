"""code/engineservices/input/hid/hidxinputdriver.cpp: HID::XInputDriver, over an XInput whose pads lie in memory"""
import random
import struct

from test_hid_directinput import IMPORTS
from test_hid_inputmanager import manager

rng = random.Random(5)
PADS = 0x5FF800  # the stand-in XInput's answers: {connected, has capabilities, state, capabilities} for each pad
GONE = 1167


def pad(buttons=0, lt=0, rt=0, lx=0, ly=0, rx=0, ry=0, packet=7):
    return struct.pack("<IHBB4h", packet, buttons, lt, rt, lx, ly, rx, ry)


def caps(kind=1, sub=1, left=0xFFFF, right=0xFF):
    return struct.pack("<BBH12xHH", kind, sub, 4, left, right)


def get_state(r):
    r.m.calls.append(("XInputGetState", r.i32(0)))
    p = PADS + 0x40 * r.i32(0)
    if not r.read(p, 1)[0]:
        return GONE
    r.write(r.arg(1), r.read(p + 8, 16))
    return 0


def get_caps(r):
    r.m.calls.append(("XInputGetCapabilities", r.i32(0), r.i32(1)))
    p = PADS + 0x40 * r.i32(0)
    if not r.read(p + 1, 1)[0]:
        return GONE
    r.write(r.arg(2), r.read(p + 24, 20))
    return 0


def rumble_update(r):
    r.m.calls.append(("CRumble::Update", r.arg(0), r.f32(1), r.f32(2), r.arg(3) & 0xFF))
    r.write(r.arg(0) + 0x88, struct.pack("<ff", 0.25, 0.75))


def seen(name, *widths):
    def fn(r):
        r.m.calls.append((name, r.arg(0), *(r.f32(i + 1) if n == "f" else r.arg(i + 1) & ((1 << 8 * n) - 1)
                                            for i, n in enumerate(widths))))
    return fn


FAKES = {"XInputGetState": get_state, "XInputGetCapabilities": get_caps,
         "XInputSetState": lambda r: r.m.calls.append(("XInputSetState", r.i32(0), r.read(r.arg(1), 4))),
         "?Update@CRumble@HID@@QEAAXMM_N@Z": rumble_update,
         "?StartRumble@CRumble@HID@@QEAAXEAEBV?$CSmartPtr@VIRumbleController@HID@@@@MMM@Z":
             seen("CRumble::StartRumble", 1, 8, "f", "f", "f"),
         "?StopRumble@CRumble@HID@@QEAAXEM@Z": seen("CRumble::StopRumble", 1, "f")}


def info(states=(pad(), pad()), cap=caps(), idle=1.5, index=0, connected=1, on=1, number=0):
    return struct.pack("<I", 1) + bytes(range(number, number + 16)) + b"".join(states) + cap + \
        struct.pack("<fIBB2x", idle, index, connected, on)


def driver(w, devices=None, current=0, amplitudes=(0.5, 0.125), paused=0):
    d = struct.pack("<QQ", w.va("??_7XInputDriver@HID@@6B@"), w.va("??_7CRumble@HID@@6B@")) + bytes(0x80)
    d += struct.pack("<fffB3x", *amplitudes, 240.0, paused)
    devices = list(devices or []) + [info(number=i) for i in range(len(devices or []), 4)]
    return w.alloc(d + b"".join(devices) + struct.pack("<II", 0xABCD, current))


CASES = []


def sym(method, tail):
    return f"?{method}@XInputDriver@HID@@{tail}"


def case(method, tail, ret, inputs):
    CASES.append({"name": sym(method, tail), "ret": ret, "inputs": inputs, "fakes": FAKES, "imports": IMPORTS})


# every way the pad in use can be there or not: its low 16 bits count
WHERE = [(0, 1), (2, 1), (3, 0), (4, 1), (0x10001, 1), (0xFFFF, 1)]


def each(*args, devices=(info(),)):
    out = []
    for d in devices:
        for cur, connected in WHERE:
            def setup(w, d=d, cur=cur, connected=connected):
                d = d[:0x50] + bytes([connected]) + d[0x51:]
                return [driver(w, [info(connected=0) if i != cur & 0xFFFF else d for i in range(4)], cur), *args]
            out.append(setup)
    return out


KINDS = [info(cap=caps(k, s)) for k in (0, 1, 2, 3, 4) for s in (range(11) if k == 1 else (0, 1, 8))]
case("GetDeviceType", "UEBA?AW4DeviceType@2@K@Z", "u32", each(1, devices=KINDS))
case("GetDeviceSubType", "UEBA?AW4DeviceSubType@2@K@Z", "u32", each(1, devices=KINDS))
case("GetDeviceSpecificType", "UEBA?AW4DeviceSpecificType@2@K@Z", "u32", each(1))
case("GetDeviceUserProfileId", "UEBA_KK@Z", "u64", each(1))
case("GetDeviceGUID", "UEBAAEBVGUID@2@K@Z", "ptr", each(1))
case("GetDeviceProductGUID", "UEBAAEBVGUID@2@K@Z", "ptr", each(1) + [
    lambda w: (w.u32(w.va("?$S7@?4??GetDeviceProductGUID@XInputDriver@HID@@UEBAAEBVGUID@3@K@Z@4IA"), 3), [driver(w), 1])[1]])
case("GetDeviceName", "UEBAPEBGK@Z", "wstr", each(1, devices=KINDS))
case("GetDeviceIdleTime", "UEBAMK@Z", "float", each(1))
case("GetInputCount", "UEAAEK@Z", "u8", each(1))
case("GetInputType", "UEAA?AW4InputType@2@KE@Z", "u32", [f for i in (0, 13, 14, 15, 16, 19, 20, 255) for f in each(1, i)])
case("GetInputName", "UEAAPEBGKE@Z", "wstr", [f for i in (*range(21), 255) for f in each(1, i)])
case("GetInputIndex", "UEAAJKW4SpecificInput@2@@Z", "u32", [f for i in range(4) for f in each(1, i)])
case("GetLowLevelInputIndex", "UEAAJKE@Z", "u32", [f for i in (0, 19, 20, 255) for f in each(1, i)])
case("IsGameController", "UEBA_NK@Z", "bool", each(1))
case("ClearDeviceInput", "UEAAXK@Z", "void", each(1, devices=[info((pad(1, 2, 3, 4, 5, 6, 7), pad(8, 9)))]))
AXES = [0, 1, -1, 7849, -7849, 20000, 23170, -23171, 32766, 32767, -32767, -32768]
STICKS = [(x, y) for x in AXES for y in (0, 1, 23170, -32768)]
PADS_SEEN = [pad(rng.getrandbits(16), rng.choice((0, 1, 30, 128, 255)), rng.choice((0, 77, 255)), *a, *b)
             for a, b in zip(STICKS, STICKS[::-1])] + [pad(1 << b) for b in range(16)]
VALUES = [(lambda w, i=i, a=a, f=f, n=n: [driver(w, [info((a, PADS_SEEN[3]), index=n)]), 1, i, f])
          for i in (*range(21), 255) for a in PADS_SEEN[i % 4::4] for f, n in ((0, 0), (1, 1))]
case("GetInputValue", "AEAAMKEW4FrameIndex@InputDriver@2@@Z", "float",
     VALUES + [(lambda w, s=s: [driver(w, [info((s, s))]), 1, i, 0]) for i in range(14, 20) for s in PADS_SEEN]
     + each(1, 0, 0, devices=[info((pad(1), pad()))]))
case("GetInputValue", "UEAAMKE@Z", "float", [(lambda w, v=v: v(w)[:3]) for v in VALUES[::5]])
case("IsButtonDown", "UEAA_NKEW4TestMode@InputDriver@2@W4FrameIndex@42@@Z", "bool", [
    (lambda w, i=i, t=t, f=f, s=s: [driver(w, [info((s, pad()), index=0)]), 1, i, t, f])
    for i in (0, 14, 16, 17) for t in range(4) for f in (0, 1)
    for s in (pad(1, 165, 0, 32767, 9000), pad(0, 166, 0, -32768, 0), pad(0, 255, 0, 21298, 30000), pad(0, 0, 0, 30000, 21299))])
case("SetDeadzone", "UEAAXPEAMJ@Z", "void", [
    (lambda w, n=n, d=struct.pack("<20f", *(rng.uniform(-1, 1) for _ in range(20))): [driver(w), d, n])
    for n in (0, 1, 3, 4, 5, 14, 16, 20, 0xFFFFFFFF)]
    + [lambda w: [driver(w), struct.pack("<20f", *[1.0] * 20), 20]])
EDGES = [pad(), pad(1), pad(0x8000), *(pad(lt=v) for v in (30, 31)), *(pad(rt=v) for v in (30, 31)),
         *(pad(**{a: s * v}) for a, z in (("lx", 7849), ("ly", 7849), ("rx", 8689), ("ry", 8689)) for v in (z, z + 1)
           for s in (1, -1)), pad(lx=-32768)]
case("IsDeviceIdle", "CA_NAEBU_XINPUT_STATE@@@Z", "bool", [[s] for s in EDGES])
case("StartRumble", "UEAAXKEAEBV?$CSmartPtr@VIRumbleController@HID@@@@MMM@Z", "void",
     each(1, 2, 0x5000, ("f", 0.5), ("f", 0.25), ("f", 0.125)))
case("StopRumble", "UEAAXKEM@Z", "void", [f for f, (cur, _) in zip(each(1, 2, ("f", 0.5)), WHERE) if cur < 0x10000])
case("PauseRumble", "UEAAXK@Z", "void", each(1))
case("ResumeRumble", "UEAAXK@Z", "void", [
    (lambda w, cur=cur: [driver(w, current=cur, paused=1), 1]) for cur in (0, 3, 4)])
MOTORS = [info(cap=caps(left=a, right=b), connected=c, on=o) for a in (0, 1) for b in (0, 1) for c in (0, 1) for o in (0, 1)]
AMPLITUDES = [(0.5, 0.125), (1.0, 0.0), (-0.5, 2.0), (1.5, -1.0), (0.99999, 0.33333)]
case("UpdateRumbleInternal", "AEAAXXZ", "void", [
    (lambda w, d=d, a=a, p=p: [driver(w, [info(), d], 1, a, p)]) for d in MOTORS for a in AMPLITUDES[:1] for p in (0, 1)]
    + [(lambda w, a=a: [driver(w, amplitudes=a)]) for a in AMPLITUDES])
case("UpdateRumble", "UEAAXXZ", "void", [(lambda w, d=d: [driver(w, [d])]) for d in MOTORS])
for method in ("SwitchOffRumble", "SwitchOnRumble"):
    case(method, "UEAAXK@Z", "void", [(lambda w, c=c: [driver(w, [info(on=0), info(on=1)], c), 1])
                                     for c in (0, 1, 3, 4, 0x10001)])
BUTTONS = [(0, 0), (1, 0), (0, 1), (3, 1), (1, 3), (0x8000, 0x7FFF)]
case("HasThereBeenAnyKeyInput", "UEAA_NXZ", "bool", [
    (lambda w, a=a, b=b, i=i, n=n: [driver(w, [info()] * n + [info((pad(a), pad(b)), index=i)])])
    for a, b in BUTTONS for i in (0, 1) for n in (0, 3)])
case("GetAllDeviceIds", "UEBAXAEAV?$ndVector@KVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@Z", "void", [
    (lambda w, n=n: [driver(w), w.vector([struct.pack("<I", 77)] * n)]) for n in (0, 1)])


def update(pads, devices, current=0, focus=1):
    """`pads`: (connected, has capabilities, state) of each"""
    def setup(w):
        m = manager(w)
        w.u8(m + 0x117, focus)
        w.u64(w.va("?ms_instance@InputManager@HID@@1PEAV12@EA"), m)
        for i, (a, b, s) in enumerate(pads):
            w.write(PADS + 0x40 * i, struct.pack("<BB6x", a, b) + s + caps(1, 3, i, 5))
        return [driver(w, devices, current), ("f", 0.0166), 0]
    return setup


def random_update():
    return update([(rng.random() < 0.7, rng.random() < 0.8, rng.choice((pad(), pad(1), pad(lx=9000)))) for _ in range(4)],
                  [info((pad(rng.randrange(9)), pad(rng.randrange(9))), idle=rng.random(), index=rng.randrange(2),
                        connected=rng.random() < 0.7, on=rng.randrange(2)) for _ in range(4)],
                  rng.randrange(4), rng.random() < 0.8)


case("Update", "UEAAXMPEAVEventHandler@2@@Z", "void", [random_update() for _ in range(120)])
