"""Small functions whose result depends on how long a frame is: smoothing of a pawn's angles, the spawn manager's
despawning, an AI's choice of target, and the round of the sound emitters."""
import random
import struct

from spies import Vtables, spy
from test_engineservices_timer import timer

rng = random.Random(41)
F = lambda x: struct.unpack("<f", struct.pack("<f", x))[0]  # noqa: E731
vec = lambda *x: struct.pack(f"<{len(x)}f", *x)  # noqa: E731
some = lambda n=3, k=4.0: [rng.uniform(-k, k) for _ in range(n)]  # noqa: E731
TIMES = (0.0, 0.001, 1 / 144, 1 / 60, 0.1, 2.0)

DAMP = [[bytes(12), vec(*some()), vec(*some()), ("f", F(k)), ("f", F(t))] for k in (0.0, 0.1, 0.3, 5.0) for t in TIMES]
DAMP += [[bytes(12), vec(*some()), vec(*some()), ("f", 0.25), ("f", -0.25)]]
SMOOTH = [[vec(*some()), vec(*some()), ("f", F(k)), ("f", F(t)), r] for k in (0.0, 0.1, 0.3) for t in TIMES for r in (0, 1)]
ANGLES = [(0.0, 0.0), (1.0, 1.02), (1.0, 0.98), (3.1, -3.1), (-3.1, 3.1), (0.0, 1.5), (0.0, -1.5), (7.0, 1.0), (0.0, 1e-4)]
SPEED = [[0, vec(s), vec(a), vec(b), ("f", F(t))] for s in (0.0, 0.05, 60.0, -90.0) for a, b in ANGLES for t in TIMES[1:]]
SPEED += [[0, vec(rng.uniform(-180, 180)), vec(a := rng.uniform(-3, 3)), vec(a + rng.uniform(-0.1, 0.1)),
           ("f", F(rng.uniform(0.001, 0.05)))] for _ in range(100)]

OVER = "?IsOverBudget@CBudgetManager@@QEBA_NXZ"
state = {}


def spawns(groups, over, despawn=lambda a, b: (a + b) % 4 == 0, increase=(), factors=1.0):
    def setup(w):
        state["over"] = over
        va = w.alloc(0x5B8)
        for a in range(19):
            at = va + 0x28 + 0x30 * a
            w.write(at + 0x13, bytes(despawn(a, b) for b in range(19)))
            w.f32(at + 0x28, factors)
            w.u8(at + 0x2C, a in increase)
        w.write(va + 0x4E8, w.vector([struct.pack("<Q", w.alloc(bytes(0x28) + struct.pack("<i", g))) for g in groups]))
        w.u64(va + 0x5B0, 0x1234)
        return [va]
    return setup


VT = Vtables()
AGENT = VT.table("Agent", {54: ("p", lambda r: state["off"])})
PART = VT.table("AgentPart", {34: ("p", lambda r: state["target"])})
SYSTEM = VT.table("Targeting", {4: ("pf",)})


def targeting(off=0, now=50.0, last=49.0, period=0.5, force=0, target=1, ft=1 / 144):
    def setup(w):
        state["off"] = off
        timer(w, nopause=now, ft=ft)
        state["target"] = w.alloc(struct.pack("<Q", w.alloc(struct.pack("<QQQ", 0, 5, w.alloc(16) if target else 0))))
        owner = w.alloc(struct.pack("<Q", w.alloc(AGENT)) + bytes(0x1B8) + struct.pack("<Q", w.alloc(PART)))
        return [w.alloc(struct.pack("<QQff?7x", w.alloc(SYSTEM), owner, last, period, force))]
    return setup


EMITTER = VT.table("Emitter", {7: ("pf",)})
LOCK, UNLOCK = "?Lock@AdaptiveLock@Gear@@QEAAXXZ", "?Unlock@AdaptiveLock@Gear@@QEAAXXZ"
LOCKS = {LOCK: spy(LOCK, "p"), UNLOCK: spy(UNLOCK, "p")}


def emitters(w, count, last=0, silent=(), off=()):
    """A CSoundEmitterManager"""
    va, table = w.alloc(0x80), w.alloc(EMITTER)
    w.u32(va + 0x38, last)
    items = [struct.pack("<QQQII16x", w.alloc(struct.pack("<QQ", table, i)), i not in off, 0, 0 if i in silent else 1, 0)
             for i in range(count)]
    w.write(va + 0x40, w.vector(items, 48))
    return va


def rounds(*a, **k):
    return lambda w: [emitters(w, *a, **k), ("f", 0.0166)]


CASES = [
    {"name": "??$DampIIR@V?$ndAngle3@M@@@BeautifierMaths@@YA?AV?$ndAngle3@M@@V1@0MM@Z", "ret": "ptr", "inputs": DAMP},
    {"name": "??$DampIIR@V?$ndVec_tpl@M$02@@@BeautifierMaths@@YA?AV?$ndVec_tpl@M$02@@V1@0MM@Z", "ret": "ptr", "inputs": DAMP},
    {"name": "??$SmoothValue@V?$ndVec_tpl@M$02@@@IKGroundFollowMaths@@YAXAEAV?$ndVec_tpl@M$02@@V1@MM_N@Z", "ret": "void",
     "inputs": SMOOTH},
    {"name": "?ComputeAngularSpeed@CPawnBeautifier@@IEAAXAEAMV?$ndAngle@M@@1M@Z", "ret": "void", "inputs": SPEED,
     "imports": {"fmodf": lambda r: ("f", __import__("math").fmod(r.f32(0), r.f32(1)))}},
    {"name": "?UpdateAggressiveDespawning@CSpawnManager@@AEAAXXZ", "ret": "void",
     "fakes": {OVER: spy(OVER, "p", lambda r: state["over"])},
     "inputs": [spawns(g, o, increase=i, factors=f) for g in ([], [3], [0, 7, 18, 7]) for o in (0, 1)
                for i in ((), (2, 11, 18)) for f in (1.0, 0.7)]},
    {"name": "?Update@CTargetingSystem@@QEAAXXZ", "ret": "void", "fakes": VT.fakes,
     "inputs": [targeting(), targeting(off=1), targeting(last=49.75), targeting(last=49.5), targeting(last=-1.0),
                targeting(last=-1.0, period=1000.0), targeting(last=49.9, force=1), targeting(last=49.9, target=0),
                targeting(last=0.0, period=60.0), targeting(last=-1.0, ft=0.0)]},
    {"name": "?UpdateObstruction@CSoundEmitterManager@@QEAAXM@Z", "ret": "void", "fakes": VT.fakes | LOCKS,
     "inputs": [rounds(n, last) for n in (0, 1, 2, 5, 6, 7, 40) for last in (0, 1, 4, 6, 39, 90)]
     + [rounds(12, 3, silent=(4, 5, 9)), rounds(12, 11, off=(0, 1, 2, 11)), rounds(6, 2, silent=range(6))]},
]
