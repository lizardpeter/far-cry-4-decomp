"""The engine thread's view of the renderer (scenerendererfacade.cpp), the device lock, and the timing that paces the
engine thread (gputiming.cpp)."""
import random
import struct

from spies import Vtables, instance, spy
from test_engineservices_timer import FREQUENCY, IMPORTS, PERIOD, SLEEP, clock

rng = random.Random(14)
VT = Vtables()
state = {}
DEVICE = VT.table("Device", {20: ("p",), 95: ("p", lambda r: state["fullscreen"])})
RENDERER = VT.table("Renderer", {1: ("p",)})
ACCESS = "?ms_blockDeviceAccessCS@CRenderDevice@Device3D@@1JC"
SYNC, THREAD = "?SynchronizeAndRender@CSceneRenderer@@IEAAX_N@Z", "?IsEngineThread@CEngineServices@@QEAA_NXZ"
FALLBACK = "?SetDeviceAccessFallback@CRenderDevice@Device3D@@SAXW4Enum@RTBlock@2@0K00@Z"
FAKES = VT.fakes | {SYNC: spy(SYNC, "pb"), THREAD: spy(THREAD, "p", 1), FALLBACK: spy(FALLBACK, "uuuuu")}


def facade(*args, renderer=1, once=1, fullscreen=0, percent=0.25, rate=1 / 60):
    def setup(w):
        state["fullscreen"] = fullscreen
        w.u64(w.va(instance("CEngineServices")), w.alloc(0x100))
        w.u64(w.va("?ms_instance@CRenderDevice@Device3D@@1PEAV12@EA"), w.alloc(struct.pack("<Q", w.alloc(DEVICE))))
        w.u64(w.va(instance("CSceneRenderer")), w.alloc(struct.pack("<QB43xfff", w.alloc(RENDERER), once, percent, 0.5, rate))
              if renderer else 0)
        return list(args)
    return setup


def f(name, ret, inputs):
    return {"name": f"?{name}@SceneRendererFacade@@SA{'M' if ret == 'float' else '_N' if ret == 'bool' else 'X'}XZ",
            "ret": ret, "fakes": FAKES, "inputs": inputs}


BOTH = [facade(renderer=r) for r in (0, 1)]


def milliseconds(r):
    """Time goes on by a step each time it is read; the lock may be let go in the meantime."""
    state["reads"] += 1
    r.m.calls.append(("GetMilliSec",))
    if state["reads"] == state["after"]:
        r.m.write(r.m.vas[ACCESS][0], struct.pack("<i", state["then"]))
    state["now"] = state["now"] + state["step"] & 0xFFFFFFFF
    return state["now"]


def access(start, args, then=0, after=0, now=0, step=30):
    def setup(w):
        state.update(reads=0, after=after, then=then, now=now, step=step)
        w.u32(w.va(ACCESS), start)
        return list(args)
    return setup


BLOCK, UNBLOCK = (0, 3, 200, 1, 4), (4, 1, 0, 3, 0)
LOCKS = [access(0, BLOCK), access(1, BLOCK), access(4, UNBLOCK), access(3, UNBLOCK)]
# held by the render thread, then let go or handed to the flip while there is still time, or only at the last look
LOCKS += [access(2, BLOCK, t, a, n, s) for t in (0, 1) for a in (1, 2, 3, 6, 8) for n in (0, 0xFFFFFFA0)
          for s in (30, 199, 200) if (max(a, 2) - 1) * s < 200 or t and (a - 2) * s < 200]
LOCKS += [access(5, (5, 6, 7, 8, 9)), access(8, (5, 6, 7, 8, 9)), access(8, (5, 6, 0, 8, 9))]


def timing(step=1000, since=0.01, main=(0.016, 0.001, 0.002), last_main=(0.016, 0.002, 0.003), render=(0.015, 0.004, 0.001),
           last_render=(0.015, 0.004, 0.001), history=None, average=0.012, index=3, extra=0.5, base=0):
    def setup(w):
        now = 10**10
        clock.set(now, step)
        w.write(w.va(PERIOD), struct.pack("<d", 1 / FREQUENCY))
        times = history or [0.001 * i for i in range(30)]
        start = now - round(since * FREQUENCY)
        data = struct.pack("<12f30ffIQQQ", *main, *last_main, *render, *last_render, *times, average, index, 0x777, start,
                           start - 12345)
        va = w.alloc(bytes(0x28) + data + struct.pack("<f4x", extra))
        return [va + base]
    return setup


T = 0x28
PACE = [timing(average=a, last_main=(m, 0.002, w0), last_render=(r, g, 0.001), base=T)
        for a in (0.0, 0.004, 0.016, 0.0333, 0.2) for m, w0 in ((0.016, 0.003), (0.016, 0.012), (0.002, 0.03), (0.005, 0.0))
        for r, g in ((0.0, 0.0), (0.015, 0.004), (0.3, 0.0), (0.008, 0.02))]
PACE += [timing(average=a, last_main=(0.01, 0.0, 0.0), last_render=(0.0, 0.0, 0.0), base=T) for a in (0.0129, 0.013, 0.0131, 0.015)]
PACE += [timing(average=rng.uniform(0, 0.05), last_main=[rng.uniform(0, 0.03) for _ in range(3)],
                last_render=[rng.uniform(0, 0.03) for _ in range(3)], base=T, step=rng.randrange(10**5)) for _ in range(120)]
SWAPS = [timing(render=(t, g, 0.002), average=a, index=i, base=T, step=77) for t in (0.01, 0.08, 0.5)
         for g in (0.0, 0.0001, 0.00011, 0.01) for a in (0.0, 0.02, -1.0) for i in (0, 7, 29)]
SWAPS += [timing(render=[rng.uniform(0, 0.1) for _ in range(3)], history=[rng.uniform(0, 0.1) for _ in range(30)],
                 index=rng.randrange(30), base=T) for _ in range(30)]
CLOCKS = [timing(since=s, step=p, base=T) for s in (0.0, 0.001, 0.5, -0.001) for p in (0, 5000)]
EVENTS = {n: spy(n, "p") for n in ("?Reset@Event@Gear@@QEAAXXZ", "?WaitUntilDone@Event@Gear@@QEAAXXZ")}


def t(name, inputs, cls="CEnginePipelineTiming"):
    return {"name": f"?{name}@{cls}@@QEAAXXZ", "ret": "void", "imports": IMPORTS, "inputs": inputs,
            "fakes": EVENTS | {SLEEP: spy(SLEEP, "u")}}


CASES = [
    f("HasRenderer", "bool", BOTH), f("GetIsFullscreen", "bool", BOTH + [facade(fullscreen=1)]),
    f("ToggleFullscreen", "void", BOTH), f("OnResize", "void", BOTH),
    f("Render", "void", [facade(once=o) for o in (0, 1)]), f("Synchronize", "void", [facade()]),
    f("SynchronizeAndFlush", "void", [facade()]), f("GetVSynchWaitGPUFramePercent", "float", [facade(), facade(percent=1.5)]),
    f("GetVSynchFrameRate", "float", BOTH + [facade(rate=0.5)]),
    {"name": "?BlockRenderThread@SceneRendererFacade@@SAX_N@Z", "ret": "void", "fakes": FAKES,
     "inputs": [facade(b, renderer=r) for b in (0, 1) for r in (0, 1)]},
    {"name": FALLBACK, "ret": "void", "inputs": LOCKS, "fakes": {"?GetMilliSec@Time@Gear@@YAKXZ": milliseconds}},
    t("PreStartRenderThread", CLOCKS), t("WaitForGpuSynchEvent", CLOCKS), t("SynchMainToTargetNextGpuFrame", PACE),
    t("RenderThreadJustStarted", CLOCKS), t("SwapFrameRender", SWAPS), t("RenderThreadStopping", CLOCKS + SWAPS),
    t("ResetGpuWait", [timing()], "CGPUTiming"),
    {"name": "?AddFlipGpuWait@CGPUTiming@@QEAAXM@Z", "ret": "void",
     "inputs": [(lambda w, x=x: timing()(w) + [("f", x)]) for x in (0.0, 0.016, 3.0)]},
]
