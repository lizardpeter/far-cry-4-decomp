"""The frame loop of code/crygame/crygame.cpp: the steps of a frame, their order, flags and task types."""
import struct

from spies import Vtables, instance, spy

VT = Vtables()
T = lambda spec, slot, result=0: (slot, (spec, result))
TABLES = {cls: VT.table(cls, dict([entry])) for cls, entry in {
    "CNomadNotificationManager": T("p", 0), "CAccountManager": T("pf", 70), "CLoadingScreenManager": T("pf", 3),
    "CBaseMapObjectiveMarkerManager": T("p", 4), "IStaticBreakableManager": T("pf", 5)}.items()}
TABLES["IGameModeManager"] = VT.table("GameMode", {6: ("p", lambda r: state["editor"]), 8: ("p",)})
PROFILE = VT.table("GamerProfile", {0: ("p",)})
TERMINAL = VT.table("Terminal", {5: ("p", 0x7654320)})
CAMERA = VT.table("Camera", {31: ("pfu",)})
state = {}

SIMPLE = {n: spy(n, spec) for n, spec in {
    "?UpdatePrePhys_Step1@CEngine@@QEAAXH@Z": "pu", "?UpdatePrePhys_Entity@CEngine@@QEAAXXZ": "p",
    "?UpdatePrePhys_Step2@CEngine@@QEAAXXZ": "p", "?UpdatePhys@CEngine@@QEAAXXZ": "p", "?UpdateAI@CEngine@@QEAAXXZ": "p",
    "?UpdatePostPhys_Step1@CEngine@@QEAAXXZ": "p", "?UpdatePostPhys_Entity@CEngine@@QEAAXXZ": "p",
    "?UpdatePostPhys_Step2@CEngine@@QEAAXXZ": "p", "?OnlinePreUpdate@CEngine@@QEAAXXZ": "p", "?Render@CEngine@@QEAAXXZ": "p",
    "?SetIsInMultithreadedStep@CPhysWorld@@QEAAX_N@Z": "pb", "?GarbageCollect@CPhysWorld@@QEAAXXZ": "p",
    "?PostPhysTick@CPhysWorld@@QEAAXXZ": "p", "?UpdatePostPhysics@CGame@@IEAAXXZ": "p",
    "?UpdateBulletTraces@CBulletTracerManager@@QEAAXM@Z": "pf", "?Delete@CEntityProxy@@AEAAXXZ": "p",
    "?Update@CCinemaPostFx@@QEAAXXZ": "p", "?Update@CFCXVideoPlayer@@QEAAXM@Z": "pf",
    "?Update@CFCXPhoneCallManager@@QEAAXM@Z": "pf", "?Update@CFCXOffscreenRenderManager@@QEAAXXZ": "p",
    "?Update@CLightAndFXManager@@QEAAXM@Z": "pf", "?Update@HackManager@@QEAAXXZ": "p", "?NewFrame@CMemMng@@SAXK@Z": "u",
    "?Update@CSaveGameScheduler@@QEAAXXZ": "p", "?ToggleRecording@CFCXBenchmarkModePlayback@@SAXXZ": "",
    "?UpdateSpeed@CXGame@@AEAAXXZ": "p", "?Update@CCloudDataManager@@QEAAXM@Z": "pf",
    "?Update@CFCXOnlineManager@@QEAAXM@Z": "pf", "?Update@CIdentificationManager@@QEAAXM@Z": "pf",
    "?Update@CSteamClient@@QEAAXM@Z": "pf", "?Update@CEngineServices@@QEAAX_N@Z": "pb",
    "?Update@CTerminalManager@@QEAAXK@Z": "pu", "?Update@CSessionManager@@QEAAXM@Z": "pf",
    "?Update@COnlineServicesManager@@QEAAXM@Z": "pf", "?Update@CNetGameControllerManager@@QEAAXM@Z": "pf",
    "?BlockRenderThread@SceneRendererFacade@@SAX_N@Z": "b", "?SetAutoDelete@NomadLonerTask@@QEAAXXZ": "p",
    "?ShearsSafeSchedule@@YAXAEAVLTSync@Shears@Gear@@PEAVLonerTask@23@@Z": "pp",
    "?InsertSync@LTSync@Shears@Gear@@QEAAXXZ": "p",
    # the folded empty function, the profiler's here
    "?Capture@CPerfProfiler@@QEAAXW4CPerfProfilerCaptureType@@@Z": "p"}.items()}


def game_update(r):
    """CGame::Update may change the flags, and the game may ask for no step this frame."""
    r.m.calls.append(("CGame::Update", r.arg(0), struct.pack("<f", r.f32(1)), r.read(r.arg(2), 4)))
    r.write(r.arg(2), struct.pack("<I", state["flags"]))
    r.write(r.arg(0) + 0xFF, bytes([state["step"]]))
    return 0


def new_task(r):
    """The task gets a copy of the callback: an object and a function."""
    obj, fn = struct.unpack("<QQ", r.read(r.arg(0), 16))
    r.m.calls.append(("New", r.m.canon(obj), r.m.canon(fn), r.arg(1) & 0xFFFFFFFF))
    state["tasks"] += 1
    return 0x5550000 + 0x100 * state["tasks"]


def wait(r):
    r.m.calls.append(("WaitTasksDone", r.arg(0), r.arg(1) & 0xFFFF, r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFFFFFFFF))
    state["frames"] -= 1
    if state["frames"] <= 0:  # the message pump saw the end, or the game was quit
        w = state["game"] + (0xFC if state["how"] else 0xFD)
        r.write(w, bytes([state["how"]]))
    return 0


PUMP = "?PumpSystemMessagesNative@@YA_N_N@Z"
FAKES = SIMPLE | VT.fakes | {
    PUMP: spy(PUMP, "b", lambda r: state["quit"]),
    "?Update@CGame@@UEAAXMAEAH@Z": game_update,
    "?GetInstance@CGamerProfileManager@@SAPEAV1@XZ": lambda r: state["profile"],
    "?IsSteamVersion@CSteamClient@@SA_NXZ": lambda r: state["steam"],
    "?GetCamera@CTerminalCameraMonitor@@QEAAPEAVCCameraComponent@@XZ": spy("GetCamera", "p", lambda r: state["camera"]),
    "?IsShearsThread@CEngineServices@@QEAA_NXZ": spy("IsShearsThread", "p", lambda r: state["shears"]),
    "?New@NomadLonerTask@@SAPEAV1@V?$CSimpleCallback@$$A6AXXZ@@W4TaskType@Nomad@@@Z": new_task,
    "?WaitTasksDone@LTSync@Shears@Gear@@QEAAGGKW4WaitOnFiberMode@123@@Z": wait,
}
SINGLETONS = """CEngine CPhysWorld CCinemaPostFx CFCXVideoPlayer CFCXPhoneCallManager CFCXOffscreenRenderManager
CLightAndFXManager HackManager CPerfProfiler CSaveGameScheduler CCloudDataManager CFCXOnlineManager
CIdentificationManager CEngineServices CSessionManager CNetGameControllerManager""".split()


def world(w, flags=0xFFFF, step=1, quit=0, running=1, stop=0, dt=0.02, paused=0, cheat=0, tracer=1, refs=1, steam=0, client=1,
          camera=1, shears=0, editor=0, elsewhere=0, ai=1, recording=0, frames=1, how=0, gameflags=None, terminals=1):
    state.update(flags=flags if gameflags is None else gameflags, step=step, quit=quit, steam=steam, shears=shears,
                 editor=editor, tasks=0, frames=frames, how=how)
    put = lambda cls, va: w.u64(w.va(instance(cls)), va)
    for cls in SINGLETONS:
        put(cls, w.alloc(0x20))
    for cls, table in TABLES.items():
        put(cls, w.alloc(struct.pack("<Q", w.alloc(table))))
    put("COnlineServicesManager", w.alloc(bytes(0x10) + bytes([elsewhere])))
    put("CSteamClient", w.alloc(8) if client else 0)
    state["profile"] = w.alloc(struct.pack("<Q", w.alloc(PROFILE)))
    state["camera"] = w.alloc(struct.pack("<Q", w.alloc(CAMERA))) if camera else 0
    terminal = w.alloc(struct.pack("<Q", w.alloc(TERMINAL)))
    put("CTerminalManager", w.alloc(bytes(8) + w.vector([struct.pack("<Q", terminal)] * terminals)))
    w.u64(w.va("?ms_instance@CBulletTracerManager@@0V?$TEntityHandle@VCBulletTracerManager@@@@A"),
          w.alloc(struct.pack("<QiIQ", 0, refs, 0, 0x4440 if tracer else 0)))
    w.u8(w.va("?m_aiEnabled@CFCXBenchmarkModeHelpers@@2_NA"), ai)
    w.u8(w.va("?m_recording@CFCXBenchmarkModePlayback@@1_NA"), recording)
    put("CTimer", w.alloc(bytes(0x48) + struct.pack("<dd??6x", dt, dt, paused, cheat) + bytes(0x50)))
    game = w.alloc(bytes(0xFC) + bytes([stop, running, 1, step]) + bytes(0x18) + struct.pack("<I", flags) + bytes(0x54))
    put("CGame", game)
    state["game"] = game
    return game


def g(*rest, **k):
    return lambda w: [world(w, **k), *rest]


FLAGS = [1 << i for i in range(16)] + [0, 0xFFFF, 0xBFF7, 0x5E53]
TRACES = [dict(tracer=t, refs=r, paused=p) for t in (0, 1) for r in (0, 1, 5) for p in (0, 1)]


def run(**k):
    return lambda w: [world(w, **k), w.alloc(b"\x07")]


def case(name, inputs, ret="void", real=()):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {n: f for n, f in FAKES.items() if n not in real}}


CASES = [
    # started when quitting or not yet running, it begins afresh; it ends by m_quit or by m_running
    case("?Run@CXGame@@QEAA_NAEA_N@Z", [run(frames=f, how=h, stop=s, running=r) for f in (1, 3) for h in (0, 1)
                                        for s in (0, 1) for r in (0, 1)], "bool"),
    case("?Update@CXGame@@UEAAXXZ", [g(gameflags=f, step=s, shears=h) for f in FLAGS for s in (0, 1) for h in (0, 1)]
         + [g(**t) for t in TRACES]),
    case("?PreUpdateEngine@CXGame@@QEAAXXZ", [g(gameflags=f, step=s, paused=p, recording=r, ai=a, steam=st, client=c, camera=m)
         for f in (0xFFFF, 0x4000) for s in (0, 1) for p in (0, 1) for r in (0, 1) for a in (0, 1) for st in (0, 1)
         for c in (0, 1) for m in (0, 1)] + [g(dt=0.1, cheat=1), g(dt=1e-3, cheat=1, step=0, terminals=2)]),
    case("?CheckResumeUpdate@CXGame@@QEAA_NXZ", [g(stop=s, running=r) for s in (0, 1) for r in (0, 1)], "bool"),
    case("?PostUpdateEngine@CXGame@@QEAAXXZ", [g(), g(dt=0.1, paused=1)]),
    case("?PostRenderEngine@CXGame@@QEAAXXZ", [g()]),
    case("?LoadingUpdateNetworkPump@CXGame@@QEAAXM@Z", [g(("f", 0.5), editor=e, elsewhere=s) for e in (0, 1) for s in (0, 1)]),
    case("?ProcessMessages@CXGame@@QEAAX_N0@Z", [g(a, b, quit=q, running=r) for a in (0, 1) for b in (0, 1) for q in (0, 1)
                                                 for r in (0, 1)]),
    case("?SimpleProcessMessages@CXGame@@QEAAXXZ", [g(quit=q, running=r) for q in (0, 1) for r in (0, 1)]),
    case("?UpdateEngPostPhys_Step2@CXGame@@QEAAXXZ", [g(**t) for t in TRACES]),
] + [case(f"?{n}@CXGame@@QEAAXXZ", [g(flags=f) for f in FLAGS]) for n in (
    "UpdateEngPrePhys_Step1", "UpdateEngPrePhys_Entity", "UpdateEngPrePhys_Step2", "UpdateEngPhys", "UpdateEngAI",
    "UpdateEngPostPhys_Step1", "UpdateEngPostPhys_Entity")]
