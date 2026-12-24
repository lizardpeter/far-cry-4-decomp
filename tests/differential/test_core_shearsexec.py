"""code/core/thread/shearsexec.cpp: the engine's tasks for Shears."""
import struct

from test_shears import SHEARS, log

CALLBACK, INVOKER = 0x181CCBA60, 0x181CCBA70  # stand for a callback's function and an invoker's Clone
DESTROY = 0x181CCBE40
state = {}


def globals_of(w):
    tasks = w.alloc(bytes(0x208))
    w.u64(w.va("?ms_instance@NomadBaseTaskProvider@Private@@1PEAU12@EA"), tasks)
    for name, at in (("Loner", 0xAAA0), ("BatchLoner", 0xBBB0)):
        w.u64(w.va(f"?g_Private{name}Dispenser@Private@@3PEAV?$LockFreeFixedSizeQueue@PEAUNomadPrivate{name}Task@Private@@$07$0PPPPPPPP"
                   "@@Gear@@EA"), at)


def callback(w, owned=0):
    """A CSimpleCallback. One that owns an invoker is cloned when copied and destroyed at the end."""
    target = 0x5000
    if owned:
        target = 1 << 63 | w.alloc(struct.pack("<QQ", w.alloc(struct.pack("<QQQ", DESTROY, 0, INVOKER)), 0))
    return w.alloc(struct.pack("<QQ", target, CALLBACK))


def task(w, owned=0, data=0):
    va = w.alloc(bytes(0x50))
    w.u64(va, w.alloc(struct.pack("<QQ", DESTROY, 0)))
    w.u64(va + 0x10, data or va)
    w.write(va + 0x40, w.read(callback(w, owned), 16))
    return va


def given(build, **settings):
    def setup(w):
        state.clear()
        state.update(settings)
        globals_of(w)
        return build(w)
    return setup


def pop(r):
    r.m.calls.append(("PopFront", r.arg(0)))
    if not state.get("spare"):
        return 0
    r.write(r.arg(1), struct.pack("<Q", state["spare"]))
    return 1


def new(owned, spare):
    def build(w):
        state["spare"] = task(w) if spare else 0
        return [callback(w, owned), 3]
    return given(build)


def exec_with(owned):
    def build(w):
        state["spare"] = task(w)
        return [w.alloc(bytes(0x28)), callback(w, owned), 2]
    return given(build)


def clone(r):
    copy = r.alloc(16)
    r.write(copy, r.read(r.arg(0), 16))
    r.m.calls.append(("Clone", r.arg(0)))
    return copy


QUEUE = "@?$LockFreeFixedSizeQueue@PEAUNomadPrivate%sTask@Private@@$07$0PPPPPPPP@@Gear@@QEAA_N"
FAKES = {
    CALLBACK: log("callback", 1), INVOKER: clone, DESTROY: log("destroy", 2),
    "?PopFront" + QUEUE % "Loner" + "AEAPEAUNomadPrivateLonerTask@Private@@@Z": pop,
    "?PushBack" + QUEUE % "Loner" + "PEAUNomadPrivateLonerTask@Private@@@Z": log("PushBack", 2, lambda r: state["room"]),
    "??0LonerTask" + SHEARS + "IEAA@XZ": lambda r: r.arg(0),
}
P, N = "@NomadPrivateLonerTask@Private@@QEAA", "NomadLonerTask@@"
TAKES = "V?$CSimpleCallback@$$A6AXXZ@@W4TaskType@Nomad@@@Z"


def case(name, ret, inputs, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {**FAKES, **more.pop("fakes", {})}, **more}


CASES = [
    case("??0" + P[1:] + "@" + TAKES, "ptr", [given(lambda w, o=o, t=t: [w.alloc(bytes(0x50)), callback(w, o), t]) for o in (0, 1) for t in (0, 8)]),
    case("?Setup" + P + "X" + TAKES, "void", [given(lambda w, a=a, b=b, t=t: [task(w, a), callback(w, b), t])
                                             for a in (0, 1) for b in (0, 1) for t in (0, 5)]),
    case("?DoExecute" + P + "XXZ", "void", [given(lambda w: [task(w)])]),
    case("?New@" + N + "SAPEAV1@" + TAKES, "ptr", [new(o, s) for o in (0, 1) for s in (0, 1)]),
    case("?DeleteCB@" + N + "IEAAXPEAVLonerTask@Shears@Gear@@@Z", "void", [
        given(lambda w, d=d: [task(w, data=d), 0], room=r) for d in (0, 0x77) for r in (0, 1)]),
    case("?ShearsExec@@YAXAEAVLTSync@Shears@Gear@@" + TAKES, "void", [
        exec_with(o) for o in (0, 1)],
         fakes={"?SetAutoDelete@" + N + "QEAAXXZ": log("SetAutoDelete", 1), "?YieldCPU@System@Gear@@YAXXZ": log("Yield", 0),
                "?Schedule@LTSync" + SHEARS + "QEAAXPEAVLonerTask@23@@Z": log("Schedule", 2)}),
]
