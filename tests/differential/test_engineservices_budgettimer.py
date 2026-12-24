"""code/engineservices/timer/budgettimer.cpp, without the queue of the fiber's work"""
import random
import struct

from test_engineservices_timer import FREQUENCY, IMPORTS, PERIOD, clock

rng = random.Random(12)
INSTANCE, HACK = "?ms_instance@CBudgetTimer@@1PEAV1@EA", "?g_HACK_LoadingTimeSliceMult@@3MA"
UPDATE = "?Update@CBudgetTimer@@QEAAXXZ"
EXEC = "?ExecOnFiber@CBudgetTimer@@QEAA_NAEBV?$CSimpleCallback0@X@@_N0@Z"
BOOST = "?GetFrameID@CTimer@@QEBAIXZ"  # any function's address: it is faked, so the callback returns its object
FLOATS = ("setup", "maxp", "maxcmd", "cool", "coolsetup", "period", "cmd", "used", "remaining", "load", "speed")


def budget(w, enabled=(1,), capacity=None, elapsed=0.0, since=0.0, step=0, onfiber=0, force=0, task=0, boost=(),
           hack=1.0, **k):
    d = dict(setup=0.005, maxp=0.004, maxcmd=0.004, cool=0.0, coolsetup=0.0, period=0.003, cmd=0.003, used=0.001,
             remaining=0.002, load=0.001, speed=5.0)
    d.update(k)
    now = 10**9
    clock.set(now, step)
    w.write(w.va(PERIOD), struct.pack("<d", 1 / FREQUENCY))
    w.f32(w.va(HACK), hack)
    t = w.alloc(struct.pack("<Qf4x", now - round(elapsed * FREQUENCY), d["remaining"]))
    va = w.alloc(struct.pack("<QQQ11f4x", 0, t, now - round(since * FREQUENCY), *(d[f] for f in FLOATS))
                 + w.vector([bytes([e]) for e in enabled], capacity or len(enabled)) + bytes(0x28)
                 + struct.pack("<I", task) + bytes(0x34) + struct.pack("<B3xIQQ", onfiber, force, 0, 0)
                 + w.vector([struct.pack("<QQ", b, w.va(BOOST)) for b in boost]) + bytes(16))
    w.u64(w.va(INSTANCE), va)
    return va


def b(*rest, **k):
    return lambda w: [budget(w, **k), *rest]


def scope(**k):
    def setup(w):
        budget(w, **k)
        return [w.alloc(1)]
    return setup


CLOCKED = [b(elapsed=e, enabled=en, remaining=r, used=u, step=s) for e in (0.0, 0.001, 0.002, 0.5) for en in ((1,), (1, 0), (0, 1))
           for r in (0.0, 0.002, 1.0) for u in (0.0, 0.01) for s in (0, 100)]
PERIODS = [dict(since=s, speed=v, used=u, maxcmd=c, cool=l, coolsetup=ls) for s in (0.001, 0.016, 0.4, 0.5, 2.0)
           for v in (0.0, 5.0, 16.0, 30.0) for u in (0.001, 0.02) for c, l, ls in
           ((0.001, 1.0, 2.0), (0.02, 0.0, 0.0), (0.02, 1.0, 1.0), (0.02, 1.0, 9.0))]
# on the edge: the cool-down just reached, the command equal to the smallest period
PERIODS += [dict(since=0.0, speed=5.0, maxcmd=0.02, cool=1.0, coolsetup=1.0),
            dict(speed=0.0, maxcmd=struct.unpack("<f", struct.pack("<f", 0.0015))[0], cool=1.0, coolsetup=3.0)]
PERIODS += [dict(boost=x) for x in ((0,), (1,), (0, 0, 1), (0, 2, 0), (256,))]
PERIODS += [{f: rng.uniform(0, 0.02) for f in FLOATS} | dict(since=rng.uniform(0, 1), speed=rng.uniform(0, 20),
            hack=rng.uniform(0, 8), cool=rng.uniform(0, 4), coolsetup=rng.choice((0.0, 2.0))) for _ in range(120)]


def forced(x, k):
    def setup(w):
        w.f32(w.va("btm_forcedPeriod"), x)
        return [budget(w, **k)]
    return setup


FORCE = [dict(force=f, onfiber=o) for f in (0, 1, 2) for o in (0, 1)]
FAKES = {UPDATE: lambda r: 0}

CASES = [
    {"name": "?Initialize@CBudgetTimer@@QEAAX_N@Z", "ret": "void", "fakes": FAKES, "observe": {UPDATE: 1},
     "inputs": [b(e, capacity=c, **k) for e in (0, 1) for c in (1, 8) for k in FORCE]},
    {"name": "?Pause@CBudgetTimer@@AEAAXXZ", "ret": "void", "imports": IMPORTS, "inputs": CLOCKED},
    {"name": "?IsElapsed@CBudgetTimer@@QEBA_NXZ", "ret": "bool", "imports": IMPORTS, "inputs": CLOCKED,
     "observe": {"?GetTimeValue@CHighPerfTimer@@SA_KXZ": 0}},
    {"name": "?ComputePeriod@CBudgetTimer@@AEAAXXZ", "ret": "void", "imports": IMPORTS,
     "fakes": {BOOST: lambda r: r.arg(0)}, "observe": {BOOST: 1},
     "inputs": [b(**k) for k in PERIODS] + [forced(0.007, PERIODS[0]), forced(0.0, dict(boost=(1,)))]},
    {"name": "?Reset@CBudgetTimer@@QEAAXXZ", "ret": "void", "imports": IMPORTS,
     "fakes": {BOOST: lambda r: r.arg(0)}, "inputs": [b(**k) for k in PERIODS]},
    {"name": "?GetCurrentLoadCost@CBudgetTimer@@QEAAMXZ", "ret": "float",
     "inputs": [b(load=x, setup=y) for x in (0.0, 0.001, 0.005, 0.02) for y in (0.005, 0.003, -1.0)]},
    {"name": "?IsFiberExecuteInProgress@CBudgetTimer@@QEBA_NXZ", "ret": "bool",
     "inputs": [b(task=t) for t in (0, 1, 2, 0xFFFFFFFE, 0xFFFFFFFF)]},
    {"name": "?FiberReturnToEngine@CBudgetTimer@@AEAA_NXZ", "ret": "bool", "inputs": [b(onfiber=o) for o in (0, 1)]},
    {"name": "?ForceFiberCompletion@CBudgetTimer@@QEAAX_N@Z", "ret": "void", "fakes": FAKES, "observe": {UPDATE: 1},
     "inputs": [b(p, **k) for p in (0, 1) for k in FORCE]},
    {"name": "?ExecTimeSlicedOnFiber@CBudgetTimer@@QEAA_NAEBV?$CSimpleCallback0@X@@_N0@Z", "ret": "bool",
     "imports": IMPORTS, "fakes": {EXEC: lambda r: r.arg(2)}, "observe": {EXEC: 4},
     "inputs": [b(0x1000, q, 0x2000, enabled=e, step=500) for q in (0, 1) for e in ((0,), (1,))]},
    {"name": "??0ScopeDisabler@CBudgetTimer@@QEAA@XZ", "ret": "ptr", "fakes": FAKES, "observe": {UPDATE: 1},
     "inputs": [scope(capacity=c, **k) for c in (1, 8) for k in FORCE]},
    {"name": "??1ScopeDisabler@CBudgetTimer@@QEAA@XZ", "ret": "void", "inputs": [scope(enabled=(1, 0))]},
    {"name": "??0Scope@CBudgetTimer@@QEAA@XZ", "ret": "ptr", "imports": IMPORTS,
     "inputs": [scope(enabled=e, remaining=r) for e in ((0,), (1,), (1, 0)) for r in (0.0, 0.003)]},
    {"name": "??1Scope@CBudgetTimer@@QEAA@XZ", "ret": "void", "imports": IMPORTS,
     "inputs": [scope(enabled=e, elapsed=0.001) for e in ((0,), (1,))]},
]
# --- giving way between the engine and the fiber
YIELD = "?YieldToFiber@Control@Shears@Gear@@QEAAXV?$ShearsFunctorR@_N@23@@Z"
IDS = ("?ms_idsTable@CEntityIdPatcher@@0PEBV?$ndVectorMap@VEntityId@@V1@U?$LessThan@VEntityId@@@@VNoLock@@V?$ndVector"
       "@U?$Pair@VEntityId@@V1@@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@@EB")
TABLE = IDS[IDS.index("PEBV") + 4:-2]
ADD, REMOVE = (f"?{n}@CEntityIdPatcher@@SAXAEBV{TABLE}@Z" for n in ("AddIdsTable", "RemoveIds"))
FRAME = "?SetFrameAllocatorForCurrentThread@CMemMng@@SAX_N@Z"
ASSIGN, SCHEDULE = "??4?$CSimpleCallback0@X@@QEAAAEAV0@AEBV0@@Z", "?Schedule@LonerTask@Shears@Gear@@QEAAXXZ"
state = {}


def give_way(r):
    """The scheduler: what is asked for, and what the other side did in the meantime"""
    f = r.arg(1)
    timer = r.m.u64(f + 0x10)
    r.m.calls.append(("yield", r.m.canon(r.m.u64(f)), timer, r.m.canon(r.m.u64(f + 0x18)), r.read(timer + 0xB8, 1)))
    r.write(timer + 0x80, struct.pack("<I", state["task"]))
    if state["ids"]:
        r.write(r.m.vas[IDS][0], struct.pack("<Q", state["ids"]))
    return 0


def updated(r):
    va = r.arg(0) + 0xE8
    r.write(va, struct.pack("<I", struct.unpack("<I", r.read(va, 4))[0] - 1))
    return 0


def scheduled(r):
    r.write(r.arg(0) + 0x28, struct.pack("<I", 3))
    return 0


FIBER = {YIELD: give_way, UPDATE: updated, SCHEDULE: scheduled, ADD: lambda r: 0, REMOVE: lambda r: 0, FRAME: lambda r: r.m.calls.append(("frame allocator", r.arg(0) & 0xFF)) or 0,
         ASSIGN: lambda r: r.write(r.arg(0), r.read(r.arg(1), 16)) or r.arg(0)}
WATCH = {UPDATE: 1, SCHEDULE: 1, ADD: 1, REMOVE: 1, ASSIGN: 2}


def fiber(task=0, ids=0, backup=None, queued=0, callbacks=False, **k):
    def setup(w):
        state.update(task=task, ids=ids)
        va = budget(w, **k)
        w.u64(w.va(IDS), 0x5000)
        if backup is not None:
            w.write(va + 0xC0, struct.pack("<QB", backup, 1))
        w.u32(va + 0xE8, queued)
        return [va, *([struct.pack("<QQ", 1, 2), struct.pack("<QQ", 3, 4)] if callbacks else [])]
    return setup


CASES += [
    {"name": "?CheckTimerFromFiber@CBudgetTimer@@QEBAXXZ", "ret": "void", "imports": IMPORTS, "fakes": FIBER, "observe": WATCH,
     "inputs": [fiber(onfiber=o, force=f, elapsed=e, ids=i, backup=b_) for o in (0, 1) for f in (0, 1) for e in (0.0, 1.0)
                for i in (0, 0x6000) for b_ in (None, 0x5000, 0x7000)]},
    {"name": "?ResumeFiber@CBudgetTimer@@AEAAXXZ", "ret": "void", "fakes": FIBER, "observe": WATCH,
     "inputs": [fiber(task=t, force=f, queued=q) for t in (0, 1, 2, 3) for f in (0, 1, 2) for q in (0, 1, 3)]},
    {"name": "?FiberExecute@CBudgetTimer@@AEAA_NAEBV?$CSimpleCallback0@X@@0@Z", "ret": "bool", "fakes": FIBER, "observe": WATCH,
     "inputs": [fiber(task=t, callbacks=True) for t in (0, 1, 2, 3)]},
]
DATA = [{"name": n, "size": 4} for n in ("btm_maxSpeed", "btm_defaultPeriod", "btm_forcedPeriod", "btm_defaultCoolDown",
        "btm_minPeriod", "btm_minPeriodMult", "btm_commandVelocity", "btm_boostModePeriod")]
