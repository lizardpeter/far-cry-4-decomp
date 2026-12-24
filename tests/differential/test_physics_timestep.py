"""CPhysWorldImpl::TimeStep: how many steps of which length a frame takes, and what is called around them."""
import random
import struct

from spies import Vtables, spy

rng = random.Random(21)
VT = Vtables()
state = {}
POOL = VT.table("ThreadPool", {6: ("p", lambda r: state["threads"]), 7: ("pu",)})
METHOD = "?{}@CPhysWorldImpl@@IEAAXM{}@Z".format
SPIES = {METHOD("PreTimeStep", "M"): "pff", METHOD("PreIteration", ""): "pf", METHOD("IterateOnce", ""): "pf",
         METHOD("PostTimeStep", ""): "pf", METHOD("PostIteration", ""): "pf",
         "?PerformDelayedChecks@CPhysWorldImpl@@IEAAXXZ": "p", "?TimeStep@CPhysRagdollEntityImpl@@QEAAXM@Z": "pf"}
NAME = "?TimeStep@CPhysWorldImpl@@QEAAXM@Z"


def world(w, rest=0.0, fixed=1 / 60, most=12, last=-1.0, ragdolls=0, pool=True, wanted=4, allowed=4, threads=4, psi=7.0):
    """A CPhysWorldImpl"""
    state["threads"] = threads
    sim = w.alloc(struct.pack("<36xff16x", 3.0, psi))
    shapes = [w.alloc(0x100) for _ in range(2)]
    table = w.alloc(POOL)
    va = w.alloc(0x240)
    w.f32(va + 0x10, last)
    w.u64(va + 0x18, w.alloc(struct.pack("<16xQ", sim)))
    w.u64(va + 0x60, w.alloc(struct.pack("<Q", table)) if pool else 0)
    w.write(va + 0x1A0, w.vector([struct.pack("<Q", w.alloc(16)) for _ in range(ragdolls)]))
    w.u64(va + 0x1E0, shapes[0])
    w.u64(va + 0x1F0, shapes[1])
    w.write(va + 0x20C, struct.pack("<fffIII", rest, fixed, 9.0, most, wanted, allowed))
    return va


def simulation(r):
    """What the simulation's times and the shapes' flags are during a step"""
    va = r.arg(0)
    r.m.calls.append((r.read(r.m.u64(r.m.u64(va + 0x18) + 0x10) + 0x24, 8), r.read(r.m.u64(va + 0x1E0) + 0xB4, 1),
                      r.read(r.m.u64(va + 0x1F0) + 0xB4, 1)))
    return 0


FAKES = VT.fakes | {n: spy(n, s, simulation if "IterateOnce" in n else 0) for n, s in SPIES.items()}


def step(dt, **k):
    return lambda w: [world(w, **k), ("f", dt)]


INPUTS = [step(dt, rest=r) for r in (0.0, 0.0012, 0.0125, 1 / 60, 0.3)
          for dt in (0.0, 1e-4, 0.0012, 0.0013, 0.0025, 0.004, 1 / 240, 1 / 144, 1 / 90, 0.0166, 1 / 60, 0.0167, 1 / 30, 0.1, 0.25)]
INPUTS += [step(0.03, ragdolls=n, pool=p, wanted=a, allowed=b, threads=t) for n in (0, 3) for p in (True, False)
           for a, b, t in ((4, 4, 4), (4, 2, 4), (2, 4, 2), (3, 6, 1))]
INPUTS += [step(0.01, last=x) for x in (0.0, 0.03, 0.0375, 0.0376, 0.2)] + [step(0.1, most=n) for n in (0, 1, 5, 6)]
INPUTS += [step(rng.uniform(0, 0.12), rest=rng.uniform(0, 0.02), fixed=rng.choice((1 / 60, 1 / 30, 1 / 100))) for _ in range(150)]


def getter(name, offset):
    def setup(w):
        impl = w.alloc(0x240)
        w.f32(impl + offset, 0.0125)
        va = w.alloc(0x140)
        w.u64(va + 0xC0, impl)
        return [va]
    return {"name": f"?{name}@CPhysWorld@@QEBAMXZ", "ret": "float", "inputs": [setup]}


CASES = [{"name": NAME, "ret": "void", "fakes": FAKES, "inputs": INPUTS}, getter("GetTotalPhysDeltaTime", 0x214),
         getter("GetTimeStepRest", 0x20C), getter("GetFixedStepTime", 0x210)]
DATA = [{"name": "g_minTickTime", "size": 4}]
