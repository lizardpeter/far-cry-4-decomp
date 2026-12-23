"""The per-frame functions of code/engine/engine.cpp, CEngineServices::Update: which systems are updated, in which order,
with what. Every system is a stand-in."""
import itertools
import random
import struct

from spies import Vtables, instance, spy

rng = random.Random(13)
VT = Vtables()
TABLES = {
    "CNomadNotificationManager": VT.table("Notification", {2: ("p",)}),
    "CMissionZoneMgr": VT.table("MissionZone", {4: ("pf",)}),
    "IAIEngine": VT.table("AI", {1: ("pf",), 2: ("pf", lambda r: ai(r)), 3: ("p", lambda r: ai(r)), 4: ("pf",)}),
}
SOUND = VT.table("Sound", {3: ("pfub",)})
ENTITIES = instance("CEntitySystem")
state = {}


def ai(r):
    """The AI's update sees the entity system's flag set."""
    r.m.calls.append(("in AI update", r.read(r.m.u64(r.m.vas[ENTITIES][0]) + 0xC0, 1)))
    return 0


# decorated name: arguments
M = {
    "?StartOfFrame@CPhysWorld@@QEAAXXZ": "p", "?ProcessExplosions@CPhysWorld@@QEAAXXZ": "p",
    "?PreTimeStep@CPhysWorld@@QEAAXXZ": "p", "?TimeStepThreadable@CPhysWorld@@QEAAXM@Z": "pf",
    "?PostTimeStep@CPhysWorld@@QEAAXXZ": "p", "?TimeStepEnd@CPhysWorld@@QEAAXM@Z": "pf",
    "?Reset@CBudgetTimer@@QEAAXXZ": "p", "?Update@CWorld@@QEAAXH@Z": "pu", "?UpdateSynchSector@CWorld@@QEAAXXZ": "p",
    "?Update@CTerminalManager@@QEAAXK@Z": "pu", "?Update@CGameModeManager@@QEAAXM@Z": "pf",
    "?PostUpdate@CGameModeManager@@QEAAXM@Z": "pf", "?Update@CMigrationController@@QEAAXM@Z": "pf",
    "?Tick@CUiManager@@QEAAXM@Z": "pf", "?Update@CSequenceManager@@QEAAXMW4ESequenceUpdateFlags@@@Z": "pfu",
    "?Update@MSAnim@@QEAAXM@Z": "pf", "?UpdateStreamingTextures@CTextureStreamingManagerImp@@AEAAXXZ": "p",
    "?StreamNewTextures@CTextureStreamingManagerImp@@AEAAXXZ": "p",
    "?Update@CEntitySystem@@QEAAXMW4EEntityUpdateStep@@@Z": "pfu",
    "?DestroyCondemnedEntities@CEntitySystem@@QEAAX_N@Z": "pb",
    "?Update@CEntityGroupManager@@QEAAXMW4EEntityUpdateFlags@@@Z": "pfu", "?Update@CAmbianceManager@@QEAAXXZ": "p",
    "?Update@CSoundOcclusionManager@@QEAAXM@Z": "pf", "?Update@CScriptCallbackSystem@@QEAAXXZ": "p",
    "?Update@CDominoDelayManager@@QEAAXM@Z": "pf", "?Update@CDominoTickManager@@QEAAXM@Z": "pf",
    "?Update@CDominoSoundManager@@QEAAXM@Z": "pf", "?Update@CDominoRealTreeManager@@QEAAXM@Z": "pf",
    "?Update@CDominoWaterLevelManager@@QEAAXM@Z": "pf", "?Update@CDominoPositionModifierManager@@QEAAXM@Z": "pf",
    "?Update@CDynamicEntityLimiter@@QEAAXW4EEntityUpdateFlags@@@Z": "pu", "?Update@CPhysWorldListener@@QEAAXM@Z": "pf",
    "?PostPhysicUpdate@CTriggerManager@@QEAAXXZ": "p", "?PostPhysUpdate@CDuniaTreePhysMgr@@QEAAXXZ": "p",
    "?PostPhysUpdate@CDuniaTreeFxMgr@@QEAAXXZ": "p", "?AdvanceTime@RTcManager@@QEAAXMH@Z": "pfu",
    "?PostUpdate@RTcManager@@QEAAXMH@Z": "pfu", "?Update@C3DEngine@@QEAAXMH@Z": "pfu",
    "?SetPlayerEntityLoadingRingRadius@C3DEngine@@QEAAXM@Z": "pf",
    "?SetPlayerTerrainLoadingRingRadius@C3DEngine@@QEAAXM@Z": "pf", "?Update@CCameraTrackRecorder@@QEAAXM@Z": "pf",
    "?Update@CEntityWindManager@@QEAAXM@Z": "pf", "?Update@CDecalManager@@QEAAXXZ": "p",
    "?Update@CSubtitleManager@@QEAAXM@Z": "pf", "?Update@CCommandRequestManager@@QEAAXXZ": "p",
    "?Update@CCommandManager@@QEAAXM@Z": "pf", "?FinalizeUpdate@CParticlesSystemMgr@@QEAAXXZ": "p",
    "?Update@CArchetypeLoader@@QEAAXXZ": "p", "?Increment3DFrameID@CBufferFrameID@@SAXXZ": "",
    "?MainUpdate@CStormCore@@QEAAXXZ": "p", "?NetworkUpdate@CStormCore@@QEAAXW4UpdateType@Core@storm@@@Z": "pu",
    "?NetworkThread_WaitForDoneEvent@CStormCore@@QEAAXXZ": "p", "?Update@CSessionManager@@QEAAXM@Z": "pf",
    "?Update@COnlineServicesManager@@QEAAXM@Z": "pf", "?Render@SceneRendererFacade@@SAXXZ": "",
    # The folded empty functions. The first is also CEngine::CheckSystemEvent and others, whose object isn't loaded.
    "?PreUpdate@C3DEngine@@QEAAXXZ": "", "?Update@CGSFPlugin@@QEAAXMK@Z": "p",
}
GSF, EMPTY = "?Update@CGSFPlugin@@QEAAXMK@Z", "?PreUpdate@C3DEngine@@QEAAXXZ"
THREAD = "?NetworkThread_Update@CStormCore@@QEAA_NW4UpdateType@Core@storm@@@Z"
FAKES = {n: spy(n, spec) for n, spec in M.items()} | VT.fakes | {
    THREAD: spy(THREAD, "pu", lambda r: state["kick"]),
    "?IsOutOfOrderUpdate@CEngineServicesConfig@@QEBA_NXZ": spy("IsOutOfOrder", "p", lambda r: state["outoforder"]),
    "?GetSoundSystem@@YAPEAVISoundSystem@@XZ": lambda r: state["sound"],
    "?HasRenderer@SceneRendererFacade@@SA_NXZ": lambda r: state["renderer"],
    "?GetPlayerEntityLoadingRingRadius@CWorld@@QEBAHXZ": spy("EntityRing", "p", lambda r: state["ring"]),
    "?GetPlayerTerrainLoadingRingRadius@CWorld@@QEBAHXZ": spy("TerrainRing", "p", lambda r: state["ring"] + 3),
}
SERVICES = "?Update@CEngineServices@@QEAAX_N@Z"
SINGLETONS = """CPhysWorld C3DEngine CTerminalManager CMigrationController CEngineServicesConfig CUiManager
CSequenceManager MSAnim CEntitySystem CEntityGroupManager CAmbianceManager CSoundOcclusionManager CScriptCallbackSystem
CDominoDelayManager CDominoTickManager CDominoSoundManager CDominoRealTreeManager CGSFPlugin CDynamicEntityLimiter
CTriggerManager IDuniaTreePhysMgr CDuniaTreeFxMgr CEntityWindManager CDecalManager CSubtitleManager CParticlesSystemMgr
CArchetypeLoader CMotionClothManager CSessionManager COnlineServicesManager IGameModeManager CBudgetTimer CInput
CScriptSystem CRequestManager""".split()
OPTIONAL = "CDominoWaterLevelManager CDominoPositionModifierManager CCommandRequestManager CCommandManager CStormCore".split()


def world(w, flags=0xFFFF, mask=0xFFFF, was=0x1000, present=True, dt=0.02, realdt=0.03, noslow=0.05, paused=0, cheat=0, kick=0,
          kicked=0, outoforder=0, renderer=1, ring=4, sectors=(3, 5, 64), editor=(0, 0), recorder=2, streaming=2,
          aiflag=0, frame_id=77):
    state.update(kick=kick, outoforder=outoforder, renderer=renderer, ring=ring)
    put = lambda name, va: w.u64(w.va(name), va)
    for i, cls in enumerate(SINGLETONS):
        put(instance(cls), w.alloc(0xD0))
    for cls in OPTIONAL:
        put(instance(cls), w.alloc(0x20) if present else 0)
    w.u8(w.m.u64(w.va(ENTITIES)) + 0xC0, aiflag)
    for cls, table in TABLES.items():
        va = w.alloc(struct.pack("<Q", w.alloc(table)) + bytes(0x20))
        put(instance(cls, "0" if cls == "IAIEngine" else "1"), va)
    state["sound"] = w.alloc(struct.pack("<Q", w.alloc(SOUND)))
    put("?RTManager@RTcManager@@2PEAV1@EA", w.alloc(8))
    put(instance("CBaseWorld"), w.alloc(bytes(0x280) + struct.pack("<iii", *sectors)))
    put(instance("CTextureStreamingManager", "0"),
        w.alloc(struct.pack("<QQ", 0, w.alloc(8) if streaming == 2 else 0)) if streaming else 0)
    track = w.alloc(bytes(0x10) + bytes([recorder == 2])) if recorder else 0
    put(instance("CCameraTracker"), w.alloc(bytes(0x18) + struct.pack("<Q", track)))
    put(instance("CEngineServices"), w.alloc(bytes(0xCE) + bytes(editor)))
    w.u32(w.va("?m_id3DFrame@CBufferFrameID@@0IA"), frame_id)
    timer = bytes(0x38) + struct.pack("<dddd??6x", 100.25, 0, dt if not paused else realdt, noslow, paused, cheat) + bytes(0x50)
    put(instance("CTimer"), w.alloc(timer))
    return w.alloc(bytes(0x58) + struct.pack("<II", was, mask) + bytes(0x28) + bytes([kicked]) + bytes(7))


def e(*rest, **k):
    return lambda w: [world(w, **k), *rest]


ONES = [1 << i for i in range(16)] + [0, 0xFFFF, 0x5E53, 0xBFF7, 0x4004, 0x4008, 0xC]
BY_FLAGS = [dict(was=f, present=p, outoforder=o, **s) for f in ONES for p in (True, False) for o in (0, 1)
            for s in ({}, dict(paused=1), dict(cheat=1))]
BY_FLAGS += [dict(was=0xFFFF, recorder=r, streaming=s, frame_id=0xFFFFFFFF, ring=-2) for r in (0, 1, 2) for s in (0, 1, 2)]
BY_FLAGS += [dict(was=0xFFFF, dt=0.0), dict(was=0xFFFF, dt=1.5, sectors=(1, 1, 1 << 20))]
STEP1 = [e(f, mask=m, was=w0, streaming=s, outoforder=o) for f in (0, 0xFFFF, 0x1000, 0x5E53, 0x80, 0x100, 0x10)
         for m in (0xFFFF, 0xEFFF, 0x1F7F) for w0 in (0, 0x1000, 0xFFFF) for s, o in ((0, 0), (1, 1), (2, 0))]
PHYS = [e(was=f, sectors=s, aiflag=a) for f in (0, 4, 8, 12, 0x4000, 0x4004, 0x400C, 0xFFFF)
        for s in ((0, 5, 1), (3, 5, 1), (-3, 5, 1), (-3, -5, 1), (3, 0, 1)) for a in (0, 1)]
ONLINE = [e(was=f, present=p, editor=ed, kick=k, kicked=kd) for f in (0, 0x400, 0x800, 0xC00) for p in (True, False)
          for ed in ((0, 0), (1, 0), (0, 1)) for k in (0, 1) for kd in (0, 1)]


def case(name, inputs, observe=None):
    # CEngineServices::Update is itself under test: only its callers get a stand-in for it
    fakes = FAKES | ({} if name == SERVICES else {SERVICES: spy(SERVICES, "pb")})
    return {"name": name, "ret": "void", "inputs": inputs, "fakes": fakes}


S_FAKES = {n: spy(n, spec) for n, spec in {
    "?Update@CTimer@@QEAAXXZ": "p", "?Update@CInput@@QEAAXXZ": "p", "?Update@CScriptSystem@@QEAAXMMH@Z": "pffu",
    "?Update@CRequestManager@@QEAAX_N@Z": "pb", "?Update@CDirectoryChangeNotifier@@QEAAXXZ": "p"}.items()} | {
    "?GetInstance@CDirectoryChangeNotifier@@SAAEAV1@XZ": lambda r: 0x1234560}


def services(scripts, **k):
    def setup(w):
        world(w, **k)
        return [w.m.u64(w.va(instance("CEngineServices"))), scripts]
    return setup


CASES = [
    case("?OnlinePreUpdate@CEngine@@QEAAXXZ", ONLINE),
    case("?UpdatePrePhys_Step1@CEngine@@QEAAXH@Z", STEP1 + [e(0xFFFF, paused=1), e(0xFFFF, cheat=1)]),
    case("?UpdatePrePhys_Entity@CEngine@@QEAAXXZ", [e(), e(paused=1), e(dt=0.25)]),
    case("?UpdatePrePhys_Step2@CEngine@@QEAAXXZ", [e(**k) for k in BY_FLAGS]),
    case("?UpdatePhys@CEngine@@QEAAXXZ", PHYS),
    case("?UpdateAI@CEngine@@QEAAXXZ", PHYS),
    case("?UpdateAIEngine@CEngine@@AEAAXM@Z", [e(("f", 0.125), aiflag=a) for a in (0, 1)]),
    case("?UpdateAIEngine_Paused@CEngine@@AEAAXXZ", [e(aiflag=a) for a in (0, 1)]),
    case("?UpdatePostPhys_Step1@CEngine@@QEAAXXZ", [e(**k) for k in BY_FLAGS]),
    case("?UpdatePostPhys_Entity@CEngine@@QEAAXXZ", [e(), e(cheat=1)]),
    case("?UpdatePostPhys_Step2@CEngine@@QEAAXXZ", [e(**k) for k in BY_FLAGS]),
    case("?OnlinePostUpdate@CEngine@@QEAAXXZ", ONLINE),
    case("?Render@CEngine@@QEAAXXZ", [e(renderer=r) for r in (0, 1)]),
    {"name": SERVICES, "ret": "void", "fakes": S_FAKES,
     "inputs": [services(s, paused=p, cheat=c) for s, p, c in itertools.product((0, 1), repeat=3)]},
]
