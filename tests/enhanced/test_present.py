"""P0040 to P0047: swap chains, waiting, window modes and Reflex, over fake COM objects, windows and a fake display.

A case's `call` runs one function of the game. What needs several of them in a row, and the functions of enhanced/present
themselves, run in the setup (`act`), on the same memory. What only a real system can show is in native/present_test.cpp.
"""
import struct

import test_device3d as faithful
import test_graphicsrenderer_frametiming as timing
from d3d11_com import DESC, FAKES, address, decode, INTERFACES, new_object, u32s
from test_device3d import ACCESS, DEV, POINTER, REFRESH, TRIPLE, Rig, back_buffer, chain, chains, log, presenting

EXCLUSIVE_AT, BORDERLESS_AT, VSYNC_AT, MAX_FRAMES = 0x28, 0x30, 0x34, 0x114
DISCARD, FLIP_SEQUENTIAL, FLIP_DISCARD = 0, 3, 4
WAITABLE, TEARING, MODE_SWITCH = 0x40, 0x800, 2
OCCLUDED, REMOVED, RESET, INVALID_CALL, E_INVALIDARG = 0x087A0001, 0x887A0005, 0x887A0007, 0x887A0001, 0x80070057
SEMAPHORE, TIMEOUT = 0x5E30, 0x102
NOT_READY, READY, LOST = 0, 1, 2  # EReadyLevel

# --- the interfaces after Direct3D 11.0 and DXGI 1.0: one object that has all their methods, told apart by the slot
LATER, METHODS = 0x708000, 160
IIDS = {"f5e13276": "factory5", "c42abea8": "chain2", "0f97db77": "device1", "02e2fd8f": "device5", "da007691": "context4"}


class Display:
    """What the system says and does in one run: it is on the machine as `m.display`."""

    def __init__(self, has=(), refuse=lambda desc: False, tearing=1, modes=(), handle=SEMAPHORE):
        self.has, self.refuse, self.tearing, self.modes, self.handle = set(has), refuse, tearing, modes, handle
        self.tokens, self.on_wait, self.waits = 1, None, []  # the chain's semaphore starts with its latency
        self.fence, self.presents, self.results, self.foreground, self.windows = 0, [], [], True, {}
        self.fullscreen_result, self.log = 0, []


NEW = Display(has=IIDS.values())


def later(m):
    vtable = m.alloc(8 * METHODS)
    m.write(vtable, struct.pack(f"<{METHODS}Q", *(LATER + 8 * i for i in range(METHODS))))
    return m.alloc(0x80), vtable


def query(r):
    """QueryInterface: what the display has."""
    r.write(r.arg(2), bytes(8))
    if IIDS.get(r.read(r.arg(1), 4).hex()) not in r.m.display.has:
        return 0x80004002
    obj, vtable = later(r.m)
    r.write(obj, struct.pack("<QQ", vtable, r.arg(0)))
    r.write(r.arg(2), struct.pack("<Q", obj))
    return 0


def on_later(slot):
    def fn(r):
        d = r.m.display
        if slot == 28:
            r.write(r.arg(2), struct.pack("<I", d.tearing))
        elif slot in (12, 31):
            log(r, ("DeviceLatency", "ChainLatency")[slot == 31], r.arg(1) & 0xFFFFFFFF)
        elif slot == 33:
            return d.handle
        elif slot == 6:  # the hardware's list of adapters, which is empty
            return r.arg(0)
        elif slot == 68:  # CreateFence
            obj, vtable = later(r.m)
            r.write(obj, struct.pack("<QQ", vtable, 0))
            r.write(r.arg(4), struct.pack("<Q", obj))
        elif slot == 147:
            log(r, "Signal", r.arg(2))
        elif slot == 8 and r.m.u64(r.arg(0) + 8) == 1:  # an output's GetDisplayModeList
            count = struct.unpack("<I", r.read(r.arg(3), 4))[0]
            r.write(r.arg(3), struct.pack("<I", len(d.modes)))
            if r.arg(4):
                assert count >= len(d.modes), "a list too short for the modes"
                r.write(r.arg(4), b"".join(struct.pack("<7I", *x) for x in d.modes))
        elif slot == 8:
            return d.fence
        elif slot == 9:
            log(r, "SetEventOnCompletion", r.arg(1))
        return 0
    return fn


def output(m):
    obj, vtable = later(m)
    m.write(obj, struct.pack("<QQ", vtable, 1))
    return obj


def create_swap_chain(r):
    desc = r.read(r.arg(2), 0x48)
    parts = struct.unpack("<12IQ3I4x", desc)
    size, samples, count, windowed, effect, flags = parts[:2], parts[7:9], parts[10], *parts[13:]
    log(r, "CreateSwapChain", size, samples[0], count, windowed, effect, flags)
    if r.m.display.refuse((effect, flags)):
        return E_INVALIDARG
    made = new_object(r.m, "IDXGISwapChain", pointer=r.m.back_buffer, output=r.m.output)
    r.write(made + DESC, desc)
    r.m.display.tokens = 1
    r.write(r.arg(3), struct.pack("<Q", made))
    return 0


def present(r):
    d = r.m.display
    log(r, "Present", r.arg(1) & 0xFFFFFFFF, r.arg(2) & 0xFFFFFFFF)
    result = d.results.pop(0) if d.results else 0
    return result


def resize_buffers(r):
    count, width, height, _, flags = (r.arg(i) & 0xFFFFFFFF for i in range(1, 6))
    log(r, "ResizeBuffers", count, width, height, flags)
    r.write(r.arg(0) + DESC, struct.pack("<II", width, height))
    return 0


def set_fullscreen(r):
    log(r, "SetFullscreenState", r.arg(1) & 0xFFFFFFFF)
    if r.m.display.fullscreen_result == 0:
        r.write(r.arg(0) + 0x70, struct.pack("<I", r.arg(1) & 0xFFFFFFFF))
    return r.m.display.fullscreen_result


def method(interface, name):
    return address(interface, [n for n, _ in INTERFACES[interface]].index(name))


COM = {**FAKES, **{LATER + 8 * i: on_later(i) for i in range(METHODS)}, LATER: query,
       method("IDXGIFactory", "CreateSwapChain"): create_swap_chain, method("IDXGISwapChain", "Present"): present,
       method("IDXGISwapChain", "ResizeBuffers"): resize_buffers,
       method("IDXGISwapChain", "SetFullscreenState"): set_fullscreen,
       **{address(i, 0): query for i in ("IDXGIFactory", "IDXGISwapChain", "ID3D11Device", "ID3D11DeviceContext")}}


# --- Windows
def wait(r):
    d, patience = r.m.display, r.arg(1) & 0xFFFFFFFF
    d.waits.append((r.arg(0), patience))
    if d.on_wait:
        d.on_wait(d, patience)
    if r.arg(0) == SEMAPHORE and not d.tokens:
        return TIMEOUT
    d.tokens -= r.arg(0) == SEMAPHORE
    return 0


MONITOR = (1920, 0, 1920 + 2560, 1440)  # the second one, right of a 1920 x 1080
WORK = (1920, 0, 1920 + 2560, 1400)
FRAME = (16, 39)


def rect(r, at, values):
    r.write(at, struct.pack("<4i", *values))
    return 1


def set_window_pos(r):
    x, y, w, h = (r.i32(i) for i in range(2, 6))
    d = r.m.display
    d.log.append(("SetWindowPos", x, y, w, h, r.arg(6) & 0xFFFFFFFF))
    if not r.arg(6) & 3:
        d.window = (x, y, x + w, y + h)
    return 1


def set_window_long(r):
    if r.i32(1) == -16:
        r.m.display.popup = bool(r.arg(2) & 0x80000000)
    return r.m.display.log.append(("SetWindowLongA", r.i32(1), r.arg(2) & 0xFFFFFFFF)) or 1


def client_rect(r):
    x0, y0, x1, y1 = r.m.display.window
    w, h = (0, 0) if r.m.display.popup else FRAME
    return rect(r, r.arg(1), (0, 0, x1 - x0 - w, y1 - y0 - h))


WINDOWS = {
    **faithful.MODELS, "WaitForSingleObject": wait, "CloseHandle": lambda r: log(r, "CloseHandle", r.arg(0)),
    "CreateEventA": lambda r: 0xE0E0, "VirtualAlloc": lambda r: r.alloc(r.arg(1)), "VirtualFree": lambda r: 1,
    "WriteFile": lambda r: 1, "GetForegroundWindow": lambda r: 0x4440 if r.m.display.foreground else 0x9990,
    "IsIconic": lambda r: 0, "MonitorFromWindow": lambda r: 0x3330, "GetMonitorInfoA": lambda r: rect(r, r.arg(1) + 4, MONITOR)
    and rect(r, r.arg(1) + 20, WORK), "GetWindowRect": lambda r: rect(r, r.arg(1), r.m.display.window),
    "SetWindowPos": set_window_pos, "SetWindowLongA": set_window_long, "SetTimer": lambda r: log(r, "SetTimer"),
    "KillTimer": lambda r: 1, "GetWindowLongPtrA": lambda r: 0x6A6E, "GetActiveWindow": lambda r: 0,
    "SetWindowLongPtrA": lambda r: setattr(r.m, "procedure", r.arg(2)) or 1,
    "CallWindowProcA": lambda r: log(r, "game", r.arg(2) & 0xFFFFFFFF, r.arg(3)), "exit": lambda r: log(r, "exit", r.i32(0)),
    "MessageBoxA": lambda r: log(r, "MessageBoxA"), "GetModuleHandleW": lambda r: 0xD000,
    "LoadLibraryW": lambda r: 0xD100, "LoadLibraryExW": lambda r: 0,
}


def act(w, name, *args, ret="void"):
    return w.m.call(w.m.recon.exports[name], list(args), ret)


WAIT, RENDER_WAIT = "?EnhancedWaitForPresent@@YAXXZ", "?PresentWaitOnRenderThread@@YAXXZ"
APPLY = "?PresentWindowApply@@YAXXZ"
SURFACE = f"?GetSwapChainSurface{DEV}UEAA?A{POINTER}I@Z"
RESIZE, FLIP = f"?ResizeSwapChainSurfaces{DEV}QEAAXXZ", f"?Flip{DEV}UEAAXAEBUSFlipParams@2@@Z"
RESET_DEVICE = f"?ResetDevice{DEV}UEAA_NXZ"
kAPPLY = 0x83C4


def game(w, display, size=(1920, 1080), config=None, made=True, **options):
    """The device with the game's swap chain in slot 0, made by our function when `made`."""
    w.m.display = display
    display.window, display.popup = (0, 0, 656, 519), False
    r = presenting(w, 1, size=size, config=config, **options)
    r.fill_cache()
    r.put(0xC, struct.pack("<I", 1))  # GPUs
    w.write(r.config + 0x20, struct.pack("<II", *size))
    w.m.back_buffer, w.m.output = back_buffer(r), output(w.m)
    w.u32(w.va(ACCESS), 2)
    r.put(0x27B, b"\1")  # the window's style may change
    chains(r, chain(r, made=False, where=0x4440), chain(r, made=False, where=0x4450))
    if made:
        got = w.alloc(8)
        act(w, SURFACE, r.device, got, 0, ret="ptr")
        surface = w.m.u64(got)  # the caller's reference, which it gives back
        w.u32(surface + 8, struct.unpack("<I", w.read(surface + 8, 4))[0] - 1)
        w.m.calls.clear()
    return r


def names(call, *wanted):
    return [c for c in call.observed if c[0] in wanted]


# --- P0040
def factory_versions(call):
    for have in (("CreateDXGIFactory", "CreateDXGIFactory1", "CreateDXGIFactory2"), ("CreateDXGIFactory", "CreateDXGIFactory1"),
                 ("CreateDXGIFactory",)):
        def setup(w, have=have):
            w.m.display, w.m.have = Display(), have
            return [w.alloc(bytes(16)), w.alloc(8)]
        assert call(setup) == 0
        assert [c[0] for c in call.observed] == [have[-1]], f"with {have} it calls {call.observed}"


def new_chains(call):
    def attempts(display, handle=0, config=None, exclusive=False):
        def setup(w):
            r = game(w, display, made=False, config=config)
            if exclusive:
                mode = w.alloc(struct.pack("<BBBxII", 1, 0, 1, 1920, 1080))
                act(w, "?PresentSetMode@@YAXAEBUPresentMode@@@Z", mode)
            w.m.calls.clear()
            return [r.device, w.alloc(8), handle]
        call(setup)
        return [c[1:] for c in names(call, "CreateSwapChain")]

    everything = IIDS.values()
    size = (1920, 1080)
    assert attempts(Display(everything)) == [(size, 1, 3, 1, FLIP_DISCARD, WAITABLE | TEARING)], "the best, windowed"
    assert ("ChainLatency", 1) in call.observed, "one frame of latency"
    assert ("DeviceLatency", 1) not in call.observed
    assert attempts(Display(everything, tearing=0)) == [(size, 1, 3, 1, FLIP_DISCARD, WAITABLE)], "no tearing"
    assert attempts(Display())[0][-1] == WAITABLE, "without DXGI 1.5 there is no tearing"
    kinds = [a[-2:] for a in attempts(Display(everything, refuse=lambda d: True))]
    assert kinds == [(e, f) for e in (FLIP_DISCARD, FLIP_SEQUENTIAL) for f in (WAITABLE | TEARING, WAITABLE, TEARING, 0)] \
        + [(DISCARD, 0)], f"the steps down are {kinds}"
    old = attempts(Display(refuse=lambda d: d[0] != DISCARD))[-1]
    assert old == (size, 1, 1, 1, DISCARD, 0), f"the original's kind for Windows 7: {old}"
    windows8 = attempts(Display(refuse=lambda d: d != (FLIP_SEQUENTIAL, WAITABLE)))[-1]
    assert windows8[2:] == (3, 1, FLIP_SEQUENTIAL, WAITABLE)
    assert attempts(Display(everything), handle=1)[0][-1] == TEARING, "only the game's own chain is waited on"
    assert attempts(Display(everything), exclusive=True)[0][-1] == TEARING | MODE_SWITCH, "Direct3D 11 can't wait in full screen"


def initialize(call):
    call(lambda w: setattr(w.m, "display", Display(IIDS.values())) or faithful.first(w, 0))
    assert names(call, "IDXGIFactory::MakeWindowAssociation")[-1][3] == 7, "DXGI keeps its hands off the window"
    assert ("DeviceLatency", 1) in call.observed


# --- P0041
def resizing(call):
    def setup(w, size=(1280, 720)):
        r = game(w, Display(IIDS.values()))
        r.put(0x28, struct.pack("<II", *size))
        return [r.device]
    call(lambda w: setup(w, (1920, 1080)))
    assert not names(call, "ResizeBuffers", "CreateSwapChain"), "nothing to do"
    call(setup)
    assert names(call, "ResizeBuffers", "CreateSwapChain") == [("ResizeBuffers", 3, 1280, 720, WAITABLE | TEARING)]
    order = [c[0] for c in call.observed]
    assert order.index("ID3D11DeviceContext::ClearState") < order.index("ResizeBuffers")
    # The texture and the surface are gone before: the buffer has no reference but the chain's.
    released = [i for i, c in enumerate(call.observed) if c[0] == "ID3D11Texture2D::Release"]
    assert released and released[0] < order.index("ResizeBuffers"), "the back buffer is let go first"

    def by_window(w, client):
        r = game(w, Display(IIDS.values()), by_window=True, made=False)
        window = w.alloc(struct.pack("<5I", 1, 0, 0, *client))
        chains(r, chain(r, where=window))
        return [r.device]
    call(lambda w: by_window(w, (0, 0)))
    assert not names(call, "ResizeBuffers"), "a minimized window keeps its buffers"

    # Into exclusive full screen: another chain, after the old one is gone.
    def into(w):
        r = game(w, Display(IIDS.values()))
        w.u32(r.config + EXCLUSIVE_AT, 1)
        act(w, RESET_DEVICE, r.device, ret="bool")
        w.m.calls.clear()
        return [r.device]
    call(into)
    made = names(call, "CreateSwapChain", "IDXGISwapChain::Release", "ID3D11DeviceContext::Flush")
    assert [c[0].split("::")[-1] for c in made] == ["Release", "Flush", "CreateSwapChain"], made
    assert made[-1][-1] == TEARING | MODE_SWITCH
    assert ("PostMessageA", 0x4440, kAPPLY, 0, 0) in call.observed, "the window's thread is told to enter"


def window_resized(call):
    call(lambda w: [game(w, Display(IIDS.values())).device])
    assert not call.observed, "the window's thread leaves the swap chain alone"


# --- P0042
MODES = [(1920, 1080, 60, 1), (2560, 1440, 60, 1), (2560, 1440, 59940, 1000), (2560, 1440, 143981, 1000),
         (2560, 1440, 359979, 1000), (2560, 1440, 240, 1), (2560, 1440, 500, 1), (1920, 1080, 540, 1)]
MODE_LIST = [(w, h, n, d, 87, 1, 0) for w, h, n, d in MODES] + [(2560, 1440, 999, 1, 87, 2, 0)]


def enter(rate=0, size=(2560, 1440), result=0, modes=MODE_LIST, foreground=True, then=()):
    """The whole way: the setting changes, the render thread makes its chain, the window's thread enters."""
    def setup(w):
        d = Display(IIDS.values(), modes=modes)
        r = game(w, d)
        d.fullscreen_result, d.foreground = result, foreground
        settings = w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"]
        w.u32(settings + 4 * 5, rate)
        w.u32(r.config + 0x20, size[0])
        w.u32(r.config + 0x24, size[1])
        w.u32(r.config + EXCLUSIVE_AT, 1)
        act(w, RESET_DEVICE, r.device, ret="bool")
        act(w, RESIZE, r.device)
        w.m.calls.clear()
        d.log.clear()
        w.m.call(w.m.procedure, [0x4440, kAPPLY, 0, 0], "u64")
        for step in then:
            step(w, r, d)
        return [r.device]
    return setup


def reset_device(call):
    def modes(**options):
        call(enter(**options))
        return [c[2][:4] for c in names(call, "IDXGISwapChain::ResizeTarget")]
    assert modes() == [(2560, 1440, 500, 1)], "the highest rate, not an interlaced one"
    assert modes(rate=144) == [(2560, 1440, 143981, 1000)], "exact rates"
    assert modes(rate=60) == [(2560, 1440, 60, 1)]
    assert modes(rate=360) == [(2560, 1440, 359979, 1000)]
    assert modes(size=(1920, 1080)) == [(1920, 1080, 540, 1)]
    assert modes(size=(1000, 700)) == [(2560, 1440, 500, 1)], "a size it hasn't: the monitor's own"
    many = [(2560, 1440, 24 + i, 1, 87, 1, 0) for i in range(3000)]
    assert modes(modes=many) == [(2560, 1440, 3023, 1)], "no fixed length and no cap"
    assert ("SetFullscreenState", 1) in call.observed
    assert modes(foreground=False) == [], "not while another program is in front"
    # refused: borderless, over the monitor the window is on
    call(enter(result=0x887A0004))
    log_ = call.display.log
    assert ("SetWindowPos", 1920, 0, 2560, 1440, 0x204) in log_, log_

    # Another window is chosen: full screen is left and the window minimized; and back.
    def away(w, r, d):
        d.foreground = False
        w.m.call(w.m.procedure, [0x4440, 0x1C, 0, 0], "u64")
        w.m.call(w.m.procedure, [0x4440, kAPPLY, 0, 0], "u64")

    def back(w, r, d):
        d.foreground = True
        w.m.call(w.m.procedure, [0x4440, kAPPLY, 0, 0], "u64")
    call(enter(then=[away]))
    assert [c[1] for c in names(call, "SetFullscreenState")] == [1, 0]
    assert ("ShowWindow", 0x4440, 6) in call.observed
    call(enter(then=[away, back]))
    assert [c[1] for c in names(call, "SetFullscreenState")] == [1, 0, 1]

    def windowed(size, config=None):
        def setup(w):
            d = Display(IIDS.values())
            r = game(w, d, config=config)
            w.u32(r.config + 0x20, size[0])
            w.u32(r.config + 0x24, size[1])
            act(w, RESET_DEVICE, r.device, ret="bool")
            d.log.clear()
            w.m.call(w.m.procedure, [0x4440, kAPPLY, 0, 0], "u64")
            d.placed = d.window
            d.log.clear()
            d.window = (100, 100, d.window[2] - d.window[0] + 100, d.window[3] - d.window[1] + 100)  # the player moves it
            w.m.call(w.m.procedure, [0x4440, kAPPLY, 0, 0], "u64")
            return [r.device]
        call(setup)
        return call.display
    d = windowed((1280, 720))
    w, h = 1280 + FRAME[0], 720 + FRAME[1]
    assert d.placed == (1920 + (2560 - w) // 2, (1400 - h) // 2, 1920 + (2560 - w) // 2 + w, (1400 - h) // 2 + h), \
        f"in the middle of its own monitor, the client area as large as the picture: {d.placed}"
    assert not d.log, "it stays where the player puts it"
    assert windowed((5000, 5000)).placed == WORK, "no larger than the monitor"
    assert windowed((1280, 720), {BORDERLESS_AT: 1}).placed == MONITOR
    # A lost device ends the game, with the reason.
    call(lambda w: (r := game(w, Display())).put(0xCC, struct.pack("<I", LOST)) or [r.device])
    assert ("MessageBoxA",) in call.observed and ("exit", -1) in call.observed


def follows(call):
    def setup(w, by_window=False, state=0):
        r = game(w, Display(), by_window=by_window)
        r.put(0xC8, b"\1")
        w.m.kept = r.device
        return [r.device]
    call(setup)
    assert not names(call, "SetFullscreenState", "PostMessageA"), "a player who looks at another window still wants full screen"


def alt_enter(w):
    d = Display(IIDS.values())
    r = game(w, d)
    w.m.call(w.m.procedure, [0x4440, 0x104, 0x0D, 1 << 29], "u64")  # and its repeat, and its character
    w.m.call(w.m.procedure, [0x4440, 0x104, 0x0D, 3 << 29], "u64")
    w.m.call(w.m.procedure, [0x4440, 0x106, 0x0D, 1 << 29], "u64")
    w.m.call(w.m.procedure, [0x4440, 0x104, 0x41, 1 << 29], "u64")
    return r


def releasing(call):
    def setup(w):
        args = enter()(w)
        w.m.calls.clear()
        return [args[0], 0]
    call(setup)
    order = [c[0] for c in names(call, "SetFullscreenState", "IDXGISwapChain::Release")]
    assert order == ["SetFullscreenState", "IDXGISwapChain::Release"], order

    def toggled(w):
        r = alt_enter(w)
        call.fullscreen = w.read(r.device + 0xC8, 1)[0], w.read(r.config + EXCLUSIVE_AT, 1)[0]
        return [r.device, 0]
    call(toggled)
    assert call.fullscreen == (1, 1), "Alt+Enter, once"
    assert [c for c in call.observed if c[0] == "game"] == [("game", 0x104, 0x41)], "the game doesn't see it"


def shutdown(call):
    def setup(w):
        args = enter()(w)
        w.m.calls.clear()
        return args
    call(setup)
    assert names(call, "SetFullscreenState")[:1] == [("SetFullscreenState", 0)]


# --- P0043
FLIP_FAKES = {**faithful.FLIP_FAKES, **COM}


def flipping(call):
    def setup(w, vsync=0, handle=0, results=(), interval=7, before=None):
        d = Display(IIDS.values())
        r = game(w, d)
        d.results = list(results)
        settings = w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"]
        w.u32(settings + 4 * 6, vsync)
        if handle:
            act(w, SURFACE, r.device, w.alloc(8), handle, ret="ptr")
        w.m.vas_running = w.alloc(8)
        w.u64(w.va(faithful.RECORDER), w.alloc(struct.pack("<QQ", w.va("??_7CFrameRecorder@@6B@"), 0)))
        w.m.vas_capturing = w.alloc(8)
        if before:
            before(w, r, d)
        w.m.calls.clear()
        call.device = r.device
        return [r.device, w.alloc(struct.pack("<3I", handle, interval, 10))]

    def presents(**options):
        call(lambda w: setup(w, **options))
        return [c[1:] for c in names(call, "Present")]
    assert presents() == [(0, 0x200)], "at once, tearing"
    assert presents(vsync=1) == [(1, 0)], "vsync"
    assert presents(handle=1) == [(0, 0)]
    order = [c[0] for c in call.observed]
    assert "GetWindowLongA" not in order and "SetFullscreenState" not in order
    # Codes that aren't errors of the device: the next frame resizes the buffers instead of resetting everything.
    for result, level in ((0, READY), (OCCLUDED, NOT_READY), (0x087A0007, READY), (INVALID_CALL, READY), (REMOVED, LOST), (RESET, LOST), (0x887A0006, LOST)):
        call.level = None
        presents(results=[result])
        assert call.after(0xCC) == level, f"{result:X} gives level {call.after(0xCC)}"
        assert bool(names(call, "ResizeBuffers")) == (result == INVALID_CALL)


def polling(call):
    def level(now, *results):
        def setup(w):
            d = Display(IIDS.values())
            r = game(w, d)
            r.put(0xCC, struct.pack("<I", now))
            d.results = list(results)
            return [r.device]
        return call(setup), len(names(call, "Present"))
    assert level(READY) == (READY, 0) and level(NOT_READY, 0) == (READY, 1) and level(NOT_READY, OCCLUDED) == (NOT_READY, 1)
    assert level(NOT_READY, REMOVED) == (LOST, 1) and level(LOST, 0) == (LOST, 0), "a lost device stays lost"


# --- P0044, the wait
def waiting(call):
    settings = "?g_settings@@3UEnhancedSettings@@A"
    present_frame = "?PresentFrame@@YAJPEAUIDXGISwapChain@@_N@Z"

    def run(steps, has=IIDS.values(), handle=SEMAPHORE, **options):
        """steps: `present` by the render thread, `done` for a frame the display took, `wait` by the engine thread."""
        def setup(w):
            d = Display(has, handle=handle)
            r = game(w, d, **options)
            context = w.m.u64(w.va(faithful.CONTEXT))
            if not handle:
                act(w, "?PresentDeviceCreated@@YAXPEAUID3D11Device@@PEAUID3D11DeviceContext@@@Z", r.d3d, context)
            swap_chain = w.m.u64(w.m.u64(r.device + 0x268) + 8)
            call.trace = []
            for step in steps:
                d.waits = []
                if step == "present":
                    act(w, present_frame, swap_chain, 1, ret="u32")
                elif step == "occluded":
                    d.results = [OCCLUDED]
                    act(w, present_frame, swap_chain, 1, ret="u32")
                elif step == "done":
                    d.tokens += 1
                elif callable(step):
                    d.on_wait = step
                else:
                    act(w, {"wait": WAIT, "render": RENDER_WAIT}[step])
                    call.trace.append(sum(1 for _, ms in d.waits if ms == 250))
            call.tokens = d.tokens
            t = w.alloc(0x100)
            w.u64(t + 0x18, r.config)
            w.u32(r.config + MAX_FRAMES, 0)
            return [t]
        call(setup)
        return call.trace

    assert settings
    assert run(["wait"]) == [0] and call.tokens == 0, "nothing is out, and the count it starts with is taken"
    assert run(["present", "done", "wait", "wait"]) == [1, 0] and call.tokens == 0
    # In step: every frame is waited for once, and none is left over to let a later one start early.
    assert run(["present", "done", "wait"] * 50) == [1] * 50 and call.tokens == 0
    # A frame presented while the engine thread waits is waited for the next time.
    assert run(["present", "done", "present", "wait", "done", "wait"]) in ([2, 0], [2, 1])
    assert run(["occluded", "wait"]) == [0], "a frame that wasn't queued"
    # A display that takes nothing: one long wait, then none; and in step again when it comes back.
    trace = run(["present", "wait"] + ["present", "wait"] * 5 + ["done"] * 2 + ["wait"] + ["present", "done", "wait"] * 3)
    assert trace == [1] + [0] * 5 + [0] + [1] * 3 and call.tokens == 0, trace
    # The render thread waits for itself while nobody else does, and else only when two are out.
    assert run(["present", "done", "render"]) == [1]
    assert run(["wait", "present", "render", "present", "done", "done", "render"]) == [0, 0, 2]
    # A chain that can't be waited on: the fence, signalled with the frame.
    run(["present", "wait"], handle=0)
    assert ("Signal", 1) in call.observed and ("SetEventOnCompletion", 1) in call.observed, call.observed
    run(["present", "wait"], handle=0, has=())
    assert not names(call, "Signal", "SetEventOnCompletion")

    # The original's polling is off where there is something to wait for.
    def timing_with(handle):
        def setup(w):
            r = game(w, Display(IIDS.values() if handle else (), handle=handle))
            w.u32(r.config + MAX_FRAMES, 2)
            t = w.alloc(0x100)
            w.u64(t + 0x18, r.config)
            w.m.timing = t
            call.config = r.config + MAX_FRAMES
            return [t]
        return setup
    call(timing_with(SEMAPHORE))
    assert not names(call, "GetData"), "no polling"
    call(timing_with(0))
    assert names(call, "GetData"), "still the original's without one"


# --- P0045, Reflex
def reflex(call):
    ids = {0x0150E828: "Initialize", 0xAC1CA9E0: "SetSleepMode", 0x852CD1D2: "Sleep", 0xD9984C05: "Marker"}

    def run(level=1, nvidia=True, refused=False):
        def setup(w):
            w.m.display, w.m.have, w.m.nvidia, w.m.refused = Display(), ("nvapi_QueryInterface",), nvidia, refused
            settings = w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"]
            w.u32(settings + 4 * 8, level)
            w.m.ids = ids
            act(w, "?EnhancedReflexInitialize@@YAXPEAUID3D11Device@@@Z", 0xDE00)
            for _ in range(2):
                act(w, "?EnhancedReflexBeginFrame@@YAXXZ")
                act(w, "?EnhancedReflexMarker@@YAXW4EReflexMarker@@@Z", 6)
                act(w, "?EnhancedReflexMarker@@YAXW4EReflexMarker@@@Z", 2)  # the render thread, a frame behind
            act(w, "?EnhancedReflexHandOver@@YAXXZ")
            act(w, "?EnhancedReflexMarker@@YAXW4EReflexMarker@@@Z", 2)
            return timing.CLOCKS[0](w)
        call(setup)
        return names(call, "SetSleepMode", "Sleep", "Marker")
    first, *rest = run()
    assert first == ("SetSleepMode", 1, 0, 0, 1), first
    assert rest == [("Sleep",), ("Marker", 1, 0), ("Marker", 1, 6), ("Sleep",), ("Marker", 2, 0), ("Marker", 2, 6),
                    ("Marker", 2, 1), ("Marker", 2, 2), ("Marker", 2, 1)], f"markers {rest}: the render thread has no frame before the hand-over"
    assert run(level=2)[0] == ("SetSleepMode", 1, 1, 0, 1), "boost"
    assert run(level=0) == [] and run(nvidia=False) == [] and len(run(refused=True)) == 1


def nvapi(r):
    name = r.m.ids.get(r.arg(0) & 0xFFFFFFFF)
    return NVAPI_AT[name] if name else 0


def sleep_mode(r):
    version, low, boost, interval, markers = struct.unpack("<IBB2xIB", r.read(r.arg(1), 13))
    assert version == 0x1002C
    log(r, "SetSleepMode", low, boost, interval, markers)
    return 0xFFFFFFFF if r.m.refused else 0


def marker(r):
    version, frame, kind = struct.unpack("<I4xQI", r.read(r.arg(1), 20))
    assert version == 0x10058
    return log(r, "Marker", frame, kind) and 0


NVAPI_AT = {n: LATER - 0x200 + 8 * i for i, n in enumerate(("Initialize", "SetSleepMode", "Sleep", "Marker"))}
NVAPI = {NVAPI_AT["Initialize"]: lambda r: 0, NVAPI_AT["SetSleepMode"]: sleep_mode,
         NVAPI_AT["Sleep"]: lambda r: log(r, "Sleep") and 0, NVAPI_AT["Marker"]: marker}


# --- P0046, P0047
MONITOR_X, MONITOR_Y = "?ms_monitorResolutionX@CRenderCaps@@1IA", "?ms_monitorResolutionY@CRenderCaps@@1IA"
DETECT = "?DetectDesktopMonitorResolution@CRenderCaps@@SAXXZ"
AVAILABLE = "?DetectAvailableResolutions@CRenderCaps@@IEAAXAEBVCPlatformContext@@@Z"


def resolution(w):
    return tuple(struct.unpack("<I", w.read(w.va(n), 4))[0] for n in (MONITOR_X, MONITOR_Y))


def detecting(call):
    for have in (("SetProcessDpiAwarenessContext",), ("SetProcessDpiAwareness",), ("SetProcessDPIAware",)):
        def setup(w, have=have):
            w.m.display, w.m.have = Display(), have
            act(w, DETECT)
            call.size = resolution(w)
            return []
        call(setup)
        assert call.size == (2560, 1440)
        assert [c[0] for c in call.observed] == list(have), f"once, and with what there is: {call.observed}"
    assert call.observed == [("SetProcessDPIAware",)]


# What GetProcAddress finds, of what the run says the system has
EXPORTS = {
    **{n: lambda r, n=n: log(r, n) and 0 for n in ("CreateDXGIFactory", "CreateDXGIFactory1", "CreateDXGIFactory2")},
    "SetProcessDpiAwarenessContext": lambda r: log(r, "SetProcessDpiAwarenessContext"),
    "SetProcessDpiAwareness": lambda r: log(r, "SetProcessDpiAwareness") and 0,
    "SetProcessDPIAware": lambda r: log(r, "SetProcessDPIAware"), "nvapi_QueryInterface": nvapi}
EXPORT_AT = {n: LATER - 0x100 + 8 * i for i, n in enumerate(EXPORTS)}


def symbol(r):
    name = r.m.cstr(r.arg(1)).decode()
    return EXPORT_AT[name] if name in r.m.have else 0


def available(call):
    def setup(w):
        w.m.display, w.m.have = Display(), ()
        w.u32(w.va(MONITOR_X), 7680)  # as after a mode above the monitor's own size
        w.u32(w.va(MONITOR_Y), 4320)
        call.context = w.alloc(0x40)
        return [w.alloc(0x60), call.context]
    call(setup)
    assert abs(struct.unpack("<f", call.memory(call.context + 0x2C, 4))[0] - 2560 / 1440) < 1e-6


def optimal(call):
    def setup(w):
        w.m.display = Display()
        w.u32(w.va(MONITOR_X), 3840)
        w.u32(w.va(MONITOR_Y), 2160)
        call.out = w.alloc(8)
        return [call.out, call.out + 4, 1]
    assert call(setup) == 1
    assert struct.unpack("<2I", call.memory(call.out, 8)) == (3840, 2160)


# --- the functions
def with_end(check):
    """call.after(offset): a field of `call.device` after the call; call.memory(address, size); call.display. The runner
    puts the memory back at once, so they are read at the function's end."""
    def wrapped(call):
        inner = call

        class Call:
            def __call__(self, item, original=False):
                def setup(w):
                    self.w = w
                    args = item(w)
                    self.display = w.m.display
                    effects = w.m.effects

                    def kept():
                        w.m.effects = effects
                        self.heap = w.m.read(0x10000000, w.m.dirty - 0x10000000)
                        return effects()
                    w.m.effects = kept
                    return args
                result = inner(setup, original)
                self.observed = inner.observed
                return result

            def memory(self, at, size):
                return self.heap[at - 0x10000000:][:size]

            def after(self, at):
                return struct.unpack("<I", self.memory(self.device + at, 4))[0]
        check(Call())
    return wrapped


def entry(name, ret, check, fakes=None, imports=None, **more):
    return {"name": name, "ret": ret, "check": with_end(check), "fakes": {**COM, **{EXPORT_AT[n]: fn for n, fn in EXPORTS.items()}, **NVAPI, **(fakes or {})},
            "imports": {**WINDOWS, "GetProcAddress": symbol, **(imports or {})}, **more}


def query_data(r):  # ID3D11DeviceContext::GetData: done
    return log(r, "GetData") and 0


HARDWARE = {"?BeginQuery@CSystemDetectionHelper@@SAXXZ": lambda r: 0, "?EndQuery@CSystemDetectionHelper@@SAXXZ": lambda r: 0,
            "?GetHardwareInfo@CSystemDetectionHelper@@SAPEAVHardware@SystemDetection@Gear@@XZ": lambda r: output(r.m)}
BEGIN = {method("ID3D11DeviceContext", "GetData"): query_data,
         "?RecreateQueries@CGPUTiming@@AEAAXXZ": lambda r: r.write(r.arg(0), struct.pack("<Q", r.alloc(0x100))),
         "?SetDone@Event@Gear@@QEAAXXZ": lambda r: 0,
         "?Reset@Event@Gear@@QEAAXXZ": lambda r: 0,
         "?GetTimeValue@CHighPerfTimer@@SA_KXZ": lambda r: 0}
LOADED = {**timing.IMPORTS, "LoadLibraryExW": lambda r: 0xD200 if r.m.nvidia else 0}
CASES = [
    entry("CreateDXGIFactory", "u32", factory_versions),
    entry(SURFACE, "ptr", new_chains),
    entry(faithful.INITIALIZE, "void", initialize, {**faithful.START, "CreateDXGIFactory": faithful.create_factory},
          faithful.VIDEO_IMPORTS),
    entry(RESIZE, "void", resizing, imports={"GetClientRect": faithful.window_rect}),
    entry(f"?OnResizeSwapChainSurfaces{DEV}UEAAXXZ", "void", window_resized),
    entry(RESET_DEVICE, "bool", reset_device, imports={"GetClientRect": client_rect}),
    entry(f"?UpdateIsInFullscreen{DEV}QEAAXXZ", "void", follows),
    entry(f"?ReleaseSwapChain{DEV}UEAAXI@Z", "void", releasing, imports={"GetClientRect": client_rect}),
    entry(faithful.RELEASE, "void", shutdown, imports={"GetClientRect": client_rect}),
    entry(FLIP, "void", flipping, FLIP_FAKES),
    entry(f"?GetReadyLevel{DEV}UEAA?AW4EReadyLevel@2@XZ", "u32", polling),
    entry("?OnBeginFrame@CGPUTiming@@QEAAXXZ", "void", waiting, BEGIN),
    entry("?PreStartRenderThread@CEnginePipelineTiming@@QEAAXXZ", "void", reflex, BEGIN, LOADED,
          same=timing.CLOCKS),  # without an NVIDIA card nothing changes
    entry(DETECT, "void", detecting),
    entry(AVAILABLE, "void", available, HARDWARE),
    entry("?FetchOptimalResolution@?A0x660451b2@@YA_NAEAI0W4ERenderCapsScore@@@Z", "bool", optimal),
]
