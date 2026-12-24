"""code/engine/terminal: the terminals, their players and cameras"""
import random
import struct

import entity_scene as es
from entity_scene import COMPONENT_CLASS, FAKES, INVALID, READY, scene
from spies import spy

rng = random.Random(5)
CASES = []
T, M, C = "@CTerminal@@", "@CTerminalManager@@", "@CTerminalCameraMonitor@@"
E = "V?$TEntityHandle@VCEntity@@@@"
SPY_TERMINAL = es.VT.table("terminal", {6: ("pu", 0)})
FAKES = FAKES | es.VT.fakes
CAMERA = COMPONENT_CLASS + ("CCameraComponent",)


def case(name, ret, build, seeds=12, fakes=None):
    CASES.append({"name": name, "ret": ret, "inputs": scene(build, seeds, rng), "fakes": FAKES | (fakes or {})})


def cameras(s, r, at, i):
    """The monitor's cameras: loaded, dying, without a camera component or gone; and which is current."""
    made = []
    for k in range(i % 4):
        e = s.entity(100 + k, flags=READY | r.choice([0, 0, es.GARBAGE]), components=[r.choice([{"classes": CAMERA}, 0])], refs=2)
        made.append(struct.pack("<QQQ", s.handle(e) if r.random() < 0.8 else s.proxy(50 + k), 0x1000 + k, k & 1))
    if made:
        s.w.write(at + 0xB0, s.w.vector(made))
    s.w.write(at + 0xA8, struct.pack("<iB", r.choice([-1, 0, 0, 1, 2, 3]), i & 1))


def terminal(s, r, i=0):
    impl = s.w.alloc(bytes(0x1D00))
    s.w.write(impl + 0x18, struct.pack("<QB", s.handle(s.entity(1000 + i, refs=2)) if r.random() < 0.8 else s.invalid, i))
    s.w.u32(impl + 0xDC, 0x01000007)
    s.w.u32(impl + 0xE8, 0x55)
    cameras(s, r, impl + 0xF0, i)
    s.listeners = [s.w.alloc(bytes(8)) for _ in range(3)]
    if i % 4:
        s.w.write(impl + 0x1CF0, s.w.vector([struct.pack("<QQ", x, 0) for x in s.listeners[:i % 4]]))
    return s.w.alloc(struct.pack("<QQ", s.w.va("??_7CTerminal@@6B@"), impl))


def getter(name, ret, *args, seeds=24):
    case(name, ret, lambda s, r, i: [terminal(s, r, i)] + [a(s, r) for a in args], seeds)


out = lambda s, r: s.w.alloc(bytes(8))
getter(f"?GetPlayer{T}UEBA?A{E}XZ", "ptr", out)
getter(f"?GetCameraEntityId{T}QEBA?AVEntityId@@XZ", "ptr", out)
getter(f"?GetInputController{T}UEAAAEAVCInputController@@XZ", "ptr", seeds=1)
getter(f"?GetTerminalIndex{T}UEBAEXZ", "u8", seeds=3)
getter(f"?GetTerminalCameraMonitor{T}UEAAAEAVCTerminalCameraMonitor@@XZ", "ptr", seeds=1)
getter(f"?GetViewportHandle{T}UEBA?AV?$CSceneObjectHandle@VCSceneViewport@@@@XZ", "ptr", out, seeds=1)
getter(f"?GetSceneViewportID{T}QEBA?AVCSceneViewportID@@XZ", "ptr", out, seeds=1)
getter(f"?HasInputListener{T}QEBA_NPEBVITerminalInputListener@@@Z", "bool", lambda s, r: r.choice(s.listeners))


def monitor(s, r, i):
    at = s.w.alloc(bytes(0xC8))
    cameras(s, r, at, i)
    return at


for n, ret in ((f"?LockCamera{C}QEAAXXZ", "void"), (f"?UnlockCamera{C}QEAAXXZ", "void"),
               (f"?GetCamera{C}QEAAPEAVCCameraComponent@@XZ", "ptr")):
    case(n, ret, lambda s, r, i: [monitor(s, r, i)], 50)
for n in (f"?GetCameraId{C}QEBA?AVEntityId@@XZ", f"?GetCameraArchetypeResId{C}QEBA?AVCPathID@@XZ"):
    case(n, "ptr", lambda s, r, i: [monitor(s, r, i), s.w.alloc(bytes(8))], 24)


def manager(s, r, i, spies=False):
    make = (lambda k: s.w.alloc(s.vt(SPY_TERMINAL) + bytes(8))) if spies else (lambda k: terminal(s, r, k))
    m = s.w.alloc(bytes(0x60))
    for at, n in ((8, i % 4), (0x48, i // 4 % 3)):
        if n:
            s.w.write(m + at, s.w.vector([struct.pack("<Q", make(k)) for k in range(n)]))
    s.w.u64(m + 0x20, s.w.alloc(bytes(16)))
    return m


case(f"?GetTerminal{M}QEAAPEAVCTerminal@@I@Z", "ptr", lambda s, r, i: [manager(s, r, i), r.randrange(4)], 20)
case(f"?GetTerminalFocus{M}QEAA?A{E}I@Z", "ptr", lambda s, r, i: [manager(s, r, i), s.w.alloc(bytes(8)), r.randrange(4)], 20)
who = lambda r: r.choice([1000, 1001, 1002, 7, INVALID])
case(f"?GetTerminalFocusedOnEntity{M}QEAAPEAVCTerminal@@VEntityId@@@Z", "ptr", lambda s, r, i: [manager(s, r, i), who(r)], 40)
case(f"?IsFocusedOn{M}QEAA_NVEntityId@@@Z", "bool", lambda s, r, i: [manager(s, r, i), who(r)], 40)
case(f"?IsFocusedOn{M}QEAA_NAEB{E}@Z", "bool",
     lambda s, r, i: [manager(s, r, i), s.w.alloc(struct.pack("<Q", s.proxy(who(r))))], 40)
CACHE = "?Update@CViewportCache@@AEAAXXZ"
case(f"?Update{M}QEAAXK@Z", "void", lambda s, r, i: [manager(s, r, i, True), 0x1200], 12, {CACHE: spy(CACHE, "p")})
for n in ("?GetControlCamera@CViewportCache@@QEBAAEBVCControlCamera@@H@Z",
          "?GetViewportSize@CViewportCache@@QEBAAEBV?$ndVec_tpl@M$01@@H@Z"):
    CASES.append({"name": n, "ret": "ptr", "inputs": [lambda w, i=i: [w.alloc(struct.pack("<QQ", w.alloc(bytes(64)), 4)), i]
                                                     for i in range(4)]})
