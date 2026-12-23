"""The window procedure and the message pump."""
import random
import struct

from spies import Vtables, instance, spy

rng = random.Random(15)
VT = Vtables()
state = {}
SOUND = VT.table("Sound", {25: ("p", lambda r: state["mute"]), 26: ("pbf",)})
TERMINAL = VT.table("Terminal", {1: ("p", lambda r: state["controller"])})
HWND = 0xABC0
WNDPROC = "?WndProc@@YA_JPEAUHWND__@@I_K_J@Z"
MUTING = "?mutingState@?BH@??WndProc@@YA_JPEAUHWND__@@I_K_J@Z@4_NA"
KEYS = {"g_startupStickyKeys": 8, "g_startupToggleKeys": 8, "g_startupFilterKeys": 24}


def recorded(name, spec, result=0):
    return spy(name, spec, result)


def parameters(r):
    """The settings go to and from the caller's structure."""
    action, size = r.arg(0) & 0xFFFFFFFF, r.arg(1) & 0xFFFFFFFF
    get = action in (0x32, 0x34, 0x3A)
    r.m.calls.append(("SystemParametersInfo", action, size, None if get else r.read(r.arg(2), size), r.arg(3) & 0xFFFFFFFF))
    if get:
        r.write(r.arg(2) + 4, struct.pack("<I", state["keys"]) + bytes(range(size - 8)))
    return 1


FAKES = VT.fakes | {n: spy(n, spec) for n, spec in {
    "?PC_AcquireDevices@@YAX_NPEAUHWND__@@@Z": "bp", "?PC_AcquireMouse@@YAXXZ": "",
    "?PC_UpdateHIDDevicesFocus@@YAX_NPEAUHWND__@@@Z": "bp", "?PC_AddKeyboardCharacter@@YAXG@Z": ".",
    "?PC_DeviceChange@@YAX_K_J@Z": "pp", "?ResetInput@@YAX_NPEAUHWND__@@0@Z": "bpb", "?Update@CInput@@QEAAXXZ": "p",
    "?AcquireMouse@CInput@@QEAAXXZ": "p", "?ClipMouseToScreen@CInput@@QEAAXPEAUHWND__@@_N@Z": "ppb",
    "?ClearBuffer@CInput@@QEAAXXZ": "p", "?SendNotification@CNomadNotificationManager@@QEAAXK@Z": "pu",
    "?SetLoopEnabled@SceneRendererFacade@@SAX_N@Z": "b", "?OnResize@SceneRendererFacade@@SAXXZ": "",
    "?ToggleFullscreen@SceneRendererFacade@@SAXXZ": "", "?LockWorkStation@CEngineServices@@QEAAXXZ": "p"}.items()} | {
    "?GetIsFullscreen@SceneRendererFacade@@SA_NXZ": lambda r: state["fullscreen"],
    "?GetSoundSystem@@YAPEAVISoundSystem@@XZ": lambda r: state["sound"],
    "?BloombergEnable@CEngine@@QEAA_NXZ": lambda r: state["bloomberg"],
    "?GetShouldLockWorkStation@CEngineServices@@QEAA_NXZ": lambda r: state["lock"]}
IMPORTS = {"SystemParametersInfoA": parameters, "PostQuitMessage": spy("PostQuitMessage", "u"),
           "SetCursor": spy("SetCursor", "p"), "DefWindowProcA": spy("DefWindowProc", "pupp", 0x1234567890)}
CHARACTER = {"?PC_AddKeyboardCharacter@@YAXG@Z": lambda r: r.m.calls.append(("Character", r.arg(0) & 0xFFFF))}


def world(w, nomouse=0, nomouseex=0, focus=1, fullscreen=0, sound=1, mute=1, muting=0, bloomberg=0, lock=0, cinput=1,
          terminals=1, manager=1, enabled=1, keys=0x1FC):
    state.update(fullscreen=fullscreen, mute=mute, bloomberg=bloomberg, lock=lock, keys=keys)
    state["sound"] = w.alloc(struct.pack("<Q", w.alloc(SOUND))) if sound else 0
    controller = state["controller"] = w.alloc(0x160)
    w.u8(controller + 0x148, enabled)
    terminal = w.alloc(struct.pack("<Q", w.alloc(TERMINAL)))
    put = lambda cls, va: w.u64(w.va(instance(cls)), va)
    put("CTerminalManager", w.alloc(bytes(8) + w.vector([struct.pack("<Q", t) for t in ([terminal, 0], [0], [])[1 - terminals]]))
        if manager else 0)
    put("CInput", w.alloc(8) if cinput else 0)
    for cls in ("CNomadNotificationManager", "CEngine", "CEngineServices"):
        put(cls, w.alloc(8))
    put("CTimer", w.alloc(b"\x55" * 0xB0))
    for name, v in (("g_noMouseMode", nomouse), ("g_noMouseExMode", nomouseex), ("g_hasFocus", focus), (MUTING, muting)):
        w.u8(w.va(name), v)
    w.u64(w.va("g_defaultCursor"), 0x10003)
    for i, (name, size) in enumerate(KEYS.items()):
        w.write(w.va(name), struct.pack("<II", size, keys) + bytes(range(i, i + size - 8)))


def msg(message, wparam=0, lparam=0, **k):
    def setup(w):
        world(w, **k)
        return [HWND, message, wparam, lparam]
    return setup


STATES = [dict(nomouse=m, nomouseex=x) for m in (0, 1) for x in (0, 1)]
STATES += [dict(terminals=t, enabled=e) for t in (0, 1, -1) for e in (0, 1)]
STATES += [dict(focus=0), dict(fullscreen=1), dict(bloomberg=1), dict(bloomberg=1, lock=1), dict(lock=1), dict(keys=1), dict(keys=0xFFFFFFFF)]
MESSAGES = [1, 2, 5, 7, 8, 0x11, 0x16, 0x20, 0x7D, 0x100, 0x201, 0x204, 0x207, 0x211, 0x212, 0x215, 0x219, 0x231, 0x232, 0x793]
OTHERS = [0, 3, 4, 6, 9, 0x10, 0x12, 0x15, 0x17, 0x1F, 0x21, 0x7C, 0x7E, 0xFF, 0x101, 0x103, 0x104, 0x105, 0x107, 0x111, 0x113, 0x200,
          0x202, 0x203, 0x205, 0x206, 0x208, 0x20A, 0x210, 0x213, 0x214, 0x216, 0x218, 0x21A, 0x230, 0x233, 0x792, 0x794, 0x8000]
INPUTS = [msg(m, p, 0x1230045, **s) for m in MESSAGES for s in STATES for p in ((0, 1) if m in (0x793, 0x219) else (3,))]
INPUTS += [msg(m, 5, 6) for m in OTHERS]
INPUTS += [msg(m, 0, 0, manager=0, **s) for m in (7, 8, 0x201, 0x207) for s in STATES[:4]]
INPUTS += [msg(m, 0, 0, cinput=0, nomouse=1) for m in (7, 8)]
INPUTS += [msg(6, a | h << 16, 0, sound=s, mute=m, muting=g) for a in (0, 1, 2, 3) for h in (0, 1)
           for s, m in ((0, 0), (1, 0), (1, 1)) for g in (0, 1)]
INPUTS += [msg(6, 1 << 32 | a, 0, muting=1) for a in (0, 1)]
INPUTS += [msg(0x102, c, n) for c in (0x41, 0x1F600) for n in (0, 1, 7, 8, 9, 0xFFFF, 0x10000, 0x10002)]
INPUTS += [msg(0x106, c, 0) for c in (12, 13, 14, 0x1000D)]
INPUTS += [msg(0x112, c, 0) for c in (0xF100, 0xF140, 0xF170, 0xF060, 0xF101, 0xF130, 0x1F100)]


def peek(r):
    q = state["queue"]
    r.m.calls.append(("Peek", r.arg(1), r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFFFFFFFF, r.arg(4) & 0xFFFFFFFF))
    if not q:
        return 0
    r.write(r.arg(0), struct.pack("<QI4xQQIii4x", HWND, q.pop(0), len(q), 7, 0, 1, 2))
    return 1


def seen(name):
    def fake(r):
        r.m.calls.append((name, r.read(r.arg(0), 0x28)))
        return 0
    return fake


def pump(repost, *queue):
    def setup(w):
        state["queue"] = list(queue)
        return [repost]
    return setup


CASES = [
    {"name": WNDPROC, "ret": "u64", "inputs": INPUTS, "imports": IMPORTS, "fakes": FAKES | CHARACTER},
    {"name": "?EnableAccessibilityShortcutKeys@@YAX_N@Z", "ret": "void", "imports": IMPORTS,
     "inputs": [(lambda w, e=e, k=k: (world(w, keys=k), [e])[1]) for e in (0, 1) for k in (0, 1, 0x1FC, 0x1FD, 0xFFFFFFFF)]},
    {"name": "?PumpSystemMessagesNative@@YA_N_N@Z", "ret": "bool",
     "imports": {"PeekMessageA": peek, "TranslateMessage": seen("Translate"), "DispatchMessageA": seen("Dispatch"),
                 "PostMessageA": spy("PostMessage", "pupp", 1)},
     "inputs": [pump(p, *q) for p in (0, 1) for q in ((), (5,), (5, 0x201, 0xF), (0x12,), (5, 0x12), (5, 0x12, 6, 0x12, 7))]},
]
DATA = [{"name": n, "size": s} for n, s in KEYS.items()]
