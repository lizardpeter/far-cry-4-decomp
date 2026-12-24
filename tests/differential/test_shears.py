"""Shears, Gear's job system: the computer, the workers, scheduling and waiting. Windows and whatever a function hands on to
are models, whose calls are compared."""
import struct

from cpus import COMPUTERS, install

SHEARS = "@Shears@Gear@@"
CONTROL = "?g_ControlObjBuffer@Shears@Gear@@3PAEA"
STACK = 0x182DA37A8  # LTSync::ms_queue
state = {}


def log(name, count, fn=lambda r: 0):
    def model(r):
        args = [r.m.canon(r.arg(i)) for i in range(count)]
        r.m.calls.append((name, *("stack" if 0x100000 <= a < 0x200000 else a for a in args)))
        return fn(r)
    return model


def case(name, ret, inputs, imports=None, fakes=None, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "imports": {**IMPORTS, **(imports or {})}, "fakes": {**FAKES, **(fakes or {})},
            **more}


ALLOCATE, RELEASE = 0x1814F19E0, 0x1819A4830  # any two functions of the original, as the allocator's; both are faked


def release(r):
    r.m.free(r.arg(0))


def allocator(w):
    table = w.alloc(struct.pack("<QQQ", ALLOCATE, 0, RELEASE))
    w.u64(0x182C6B9B8, table)


def config(w, reserved=0, minimum=1, normal=0, fast=0, affinity=1, spin=3, fast_spin=5):
    allocator(w)
    w.write(0x182C6B9E0, struct.pack("<IIfIIiiI", 0x20000, 0x10000, 1.0, reserved, minimum, normal, fast, affinity))
    w.write(0x182C6BA04, struct.pack("<II", spin, fast_spin))


# --- the computer
def computer(name, reserved=0, minimum=1):
    def setup(w):
        c = COMPUTERS[name]
        install(w.m, c)
        state["models"] = c.models(log=True)
        config(w, reserved, minimum)
        w.u32(w.va("??_B?1??GetRef@Platform@Gear@@SAAEAV12@XZ@51"), 0)
        return [w.alloc(b"\xCC" * 0x670 + bytes(0x20))]
    return setup


def os_model(name):
    return lambda r: state["models"][name](r)


# --- workers
def logical_threads(w, count, satellites=0, gpus=1):
    info = w.va(CONTROL) + 0x4B0
    w.u32(info + 0x6C, count)
    for i in range(count + satellites + gpus):
        name = w.alloc(struct.pack("<QQQ", 1, 4, 5) + b"Core\0\0\0\0")
        w.write(info + 0x70 + 0x30 * i, struct.pack("<QQQQHHIBB", 0, 1, name, 0, i, 0, i, 0, 0))
    w.write(info + 0x670, struct.pack("<II", satellites, gpus))
    w.u32(0x182DA492C, (1 << count) - 1)
    w.u32(0x182DA37F8, (1 << count + satellites) - 1)
    w.u32(0x182DA4930, ((1 << satellites) - 1) << count)
    return info


WORKER = 0x1F0


def worker(w, index=0, mask=None, waiting=1, fast=0, thread=0x99, finish=0, fibers=(), waiting_fibers=(), current=0):
    va = w.alloc(bytes(WORKER))
    w.u64(va, w.va("??_7WorkerThread" + SHEARS + "6B@"))
    w.write(va + 0x188, struct.pack("<IIIBB2xQIIQ", 1 << index if mask is None else mask, 0xF0F0, thread, finish, fast, 0, waiting, 0,
                                    0xE000 + index))
    table = [w.alloc(struct.pack("<QIIQQQQQ", 0xF000 + i, i, 1, va, ready, 0x5A5A, w.alloc(bytes(8)), CONDITION))
             for i, ready in enumerate(fibers)]
    if fibers:
        w.u64(va + 0x1B8, w.alloc(struct.pack(f"<{len(table)}Q", *table)))
        w.u64(va + 0x1D0, w.alloc(struct.pack(f"<{len(table)}I", *range(len(table)))))
        w.u64(va + 0x1E0, w.alloc(struct.pack("<8I", *waiting_fibers, *[7] * (8 - len(waiting_fibers)))))
    w.write(va + 0x1C0, struct.pack("<III", current, len(fibers), 0))
    w.u32(va + 0x1D8, len(waiting_fibers))
    return va


CONDITION = 0x181CD17A0  # stands for a fiber's condition: true when its functor's first word is


def executor(w, workers, satellites=()):
    va = w.va(CONTROL) + 0xC70
    for at, items in ((0, workers), (0x28, satellites)):
        if items:
            block = w.alloc(struct.pack(f"<{len(items)}Q", *items))
            w.write(va + at + 0x10, struct.pack("<QQ", block, block + 8 * len(items)))
    return va


def make_executor(count, satellites=0, **settings):
    def setup(w):
        config(w, **settings)
        logical_threads(w, count, satellites)
        w.u64(w.va("?s_head@BaseTaskProvider@Shears@Gear@@0PEAV123@EA"), 0)
        return [w.alloc(b"\xCC" * 0x100)]
    return setup


def new_worker(r):
    """The worker's constructor: a vtable whose StartThread and BlockUntilStarted are observed."""
    r.m.calls.append(("WorkerThread", r.arg(0), r.arg(1), r.arg(2) & 0xFF, r.arg(3)))
    r.m.write(r.arg(0), struct.pack("<Q", r.m.vas["??_7WorkerThread" + SHEARS + "6B@"][0]))
    r.m.write(r.arg(0) + 0x104, struct.pack("<I", 0x10000 if r.arg(1) & 0x30 else 0x20000))
    return r.arg(0)


def started(r):
    r.m.calls.append(("InternalStart", r.arg(0), r.arg(1) & 0xFF, r.m.read(r.arg(0) + 0xFC, 14).hex()))
    return 1


def wake(mask, states, local=0xFF, masks=None, missing=()):
    def setup(w):
        w.u32(0x182DA492C, local)
        w.u32(0x182DA4930, 0)
        items = [0 if i in missing else worker(w, i, (masks or {}).get(i), s) for i, s in enumerate(states)]
        return [executor(w, items), mask]
    return setup


def is_worker(threads, satellites=(), missing=()):
    def setup(w):
        items = [0 if i in missing else worker(w, i, thread=t) for i, t in enumerate(threads)]
        sats = [w.alloc(struct.pack("<QII", 0, 0, t)) for t in satellites]
        executor(w, items, sats)
        return []
    return setup


def fibers(ready, waiting, current=0):
    def setup(w):
        return [worker(w, fibers=ready, waiting_fibers=waiting, current=current)]
    return setup


def running(jobs, fast=0, spin=2, waiting_fibers=0, wakes=0):
    """The worker's loop. `jobs`: whether each look for work finds some; it is told to end at the last. `wakes`: the waiting
    state a scheduler leaves at each look."""
    def setup(w):
        config(w, spin=spin, fast_spin=spin + 2)
        va = worker(w, fast=fast, fibers=[0, 0], waiting_fibers=[1][:waiting_fibers])
        state["jobs"], state["wakes"] = jobs, wakes
        state["unit"] = unit_of(w, task_of(w, 0xFFFFFFFC), 1)
        return [va]
    return setup


def look(r):
    n = sum(c[0] == "GetNextWorkUnit" for c in r.m.calls)
    r.m.calls.append(("GetNextWorkUnit", r.arg(0), r.m.read(r.arg(0) + 0x1A0, 4).hex()))
    if state["wakes"]:
        r.write(r.arg(0) + 0x1A0, struct.pack("<I", 2))
    if n >= len(state["jobs"]) - 1:
        r.write(r.arg(0) + 0x194, b"\1")
    return state["unit"] if n < len(state["jobs"]) and state["jobs"][n] else 0


def unit_of(w, task, immediate=0):
    va = w.alloc(struct.pack("<QQQQB7xIIQQ", 0, task, 0, 0, immediate, 0, 0, 0, 0))
    w.u64(va, w.alloc(struct.pack("<QQQ", 0, 0, COMPLETION)))
    return va


COMPLETION, EXECUTION = 0x181CCBA60, 0x181CCBA70  # functions that stand for a unit's OnCompletion and a task's body


def task_of(w, prionity, pending=0):
    workload = w.alloc(struct.pack("<IIIIQQQQQ", prionity, pending, 1, 0, 0, 0, 0, 0, 0))
    return w.alloc(struct.pack("<QIIQQ", workload, 0xFFFF, prionity, 0, EXECUTION))


def execute(prionity, immediate, none=False):
    def setup(w):
        state["unit"] = 0 if none else unit_of(w, task_of(w, prionity), immediate)
        return [worker(w)]
    return setup


def body(r):
    r.m.calls.append(("Execute", r.arg(0), r.arg(1), r.arg(2), r.m.read(r.arg(2) + 0x18C, 4).hex()))


def end_thread(present):
    def setup(w):
        allocator(w)
        va = worker(w, fibers=[0] * len(present))
        pointers = w.m.u64(va + 0x1B8)
        for i, p in enumerate(present):
            if not p:
                w.u64(pointers + 8 * i, 0)
        return [va]
    return setup


# --- tasks
def schedule(prionity, pending):
    def setup(w):
        return [unit_of(w, task_of(w, prionity, pending))]
    return setup


def notify(pending, count):
    return lambda w: [task_of(w, 0xFFFFFFE4, pending), count]


def add(prionity):
    def setup(w):
        task = task_of(w, prionity)
        return [task, unit_of(w, task)]
    return setup


def woken(r):
    """The flags a scheduled task gets come from an uninitialised word, but for the two lowest bits."""
    r.m.calls.append(("Wake", r.arg(0), r.arg(1) & 0xFFFFFFFF))
    for c in r.m.calls:
        if c[0] == "AddWorkUnit":
            flags = struct.unpack("<I", r.read(c[2] + 0x28, 4))[0]
            r.write(c[2] + 0x28, struct.pack("<I", flags & 3))


def status(wild=0, waiting=0, write=0, read=0, usage=0):
    return wild | waiting << 16 | (write | read << 15 | usage << 30) << 32


def sync(w, value, backlog=0, event=0, slots=None):
    entries = [0] * backlog
    for i, v in (slots or {}).items():
        entries[i] = v
    table = w.alloc(struct.pack(f"<{backlog}Q", *entries)) if backlog else 0
    return w.alloc(struct.pack("<QQQQQ", value, event, 0, table, backlog))


def sync_schedule(value, backlog=0, slots=None):
    return lambda w: [sync(w, value, backlog, slots=slots), w.alloc(bytes(0x40))]


def batch(value, enable, backlog=8):
    return lambda w: [sync(w, value, backlog), enable]


def wait(value, count, total, mode=0, event=0, in_queue=0):
    def setup(w):
        allocator(w)
        state["fiber"] = 0
        if mode == 1:
            va = worker(w, 1, fibers=[0, 0], current=1)
            storage = w.alloc(bytes(0x60))
            w.u64(storage + 0x18 + 8 * 3, va)
            state["storage"] = storage
            w.u64(0x182DA37C0, w.alloc(bytes(0x3C) + struct.pack("<I", 3)))
            state["fiber"] = w.m.u64(w.m.u64(va + 0x1B8) + 8)
        state["free event"] = in_queue and w.alloc(struct.pack("<QQ", 0, w.alloc(struct.pack("<Q", 0xE700))))
        w.u64(STACK, w.alloc(bytes(0x40)))
        return [sync(w, value, event=event and w.alloc(struct.pack("<Q", 0xE800))), count, total, mode]
    return setup


def ready(r):
    """CheckWaitingFibers in a wait on a fiber. The condition's unused word is copied uninitialised, and its thunk has
    another class's name in the original, where the linker folded them all: both are put aside."""
    fiber = state["fiber"]
    r.write(fiber + 0x20, bytes(8))
    if r.m.recon.base <= r.m.u64(fiber + 0x30) < r.m.recon.base + r.m.recon.size:
        r.write(fiber + 0x30, struct.pack("<Q", THUNK))
    r.m.calls.append(("CheckWaitingFibers", r.arg(0), r.m.u64(fiber + 0x30), r.read(fiber + 8, 8).hex()))
    return 1


THUNK = 0x1802FE470
ALLOCATED = log("allocate", 2, lambda r: r.alloc(r.arg(0) & 0xFFFFFFFF))
IMPORTS = {
    **{n: os_model(n) for n in ("GetProcessAffinityMask", "SetProcessAffinityMask", "GetSystemInfo", "GetCurrentProcess",
                                "SetThreadAffinityMask")},
    "SetEvent": log("SetEvent", 1), "WaitForSingleObject": log("Wait", 2), "CreateEventA": log("CreateEvent", 4, lambda r: 0xE900),
    "ConvertFiberToThread": log("ConvertFiberToThread", 0), "DeleteFiber": log("DeleteFiber", 1),
    "SwitchToFiber": log("SwitchToFiber", 1), "GetLogicalDriveStringsA": lambda r: 0,
}
FAKES = {ALLOCATE: ALLOCATED, RELEASE: log("release", 1, release)}
ID = [0xFFFFFFFF, 0xFFFFFFFC, 0xFFFFFFF1, 0x55555555, 0xAAAAAAAB, 0x00FF00E4]
NODE_STACK = "@?$LockFreeNodeStack@PEAVCBatchUpdateTask@@@Gear@@QEAA"
NODE = "PEAV?$LockFreeNode@PEAVCBatchUpdateTask@@@2@"

CASES = [
    case("??0HardwareInfo" + SHEARS + "AEAA@XZ", "ptr", [computer(n) for n in COMPUTERS],
         observe={"?BuildStructure@HardwareInfo" + SHEARS + "AEAAXXZ": 1},
         fakes={"?BuildStructure@HardwareInfo" + SHEARS + "AEAAXXZ": lambda r: 0}),
    case("??0Executor" + SHEARS + "AEAA@XZ", "ptr", [make_executor(*a) for a in ((1,), (2,), (3,), (8,), (5, 2))] + [
        make_executor(6, fast=2, normal=1), make_executor(2, fast=2, normal=1), make_executor(4, affinity=2)],
         fakes={"??0WorkerThread" + SHEARS + "AEAA@AEBVLogicalThreadInfo@12@_NPEAV012@@Z": new_worker,
                "?InitDefaultAffinity@TaskAffinity" + SHEARS + "CAXXZ": log("InitDefaultAffinity", 0),
                "?InternalStart@Thread@Gear@@MEAA_N_N@Z": started,
                "?BlockUntilStarted@ThreadBase@Gear@@UEAA_NK@Z": log("BlockUntilStarted", 2)}),
    case("?WakeUpWorkingForce@Executor" + SHEARS + "AEAAXVTaskAffinity@23@@Z", "void", [
        wake(0xFF, [0, 1, 2, 0]), wake(0x2, [0, 0, 0]), wake(0xFF, []), wake(0xFF, [0, 0], local=0), wake(0x100, [0, 0]),
        wake(0xF, [0, 0, 0, 0], missing=(1,)), wake(0x30, [0, 0, 0], masks={1: 0x70})]),
    case("?IsWorkerThread@Executor" + SHEARS + "SA_NXZ", "bool", [
        is_worker([]), is_worker([1, 0x1234]), is_worker([1, 2]), is_worker([1, 0x1234], missing=(0, 1)),
        is_worker([1], [2, 0x1234]), is_worker([], [3])]),
    case("?Run@WorkerThread" + SHEARS + "EEAAXXZ", "void", [running([0, 1])], observe={
        "?InternalRun@WorkerThread" + SHEARS + "AEAAXXZ": 1}, fakes={"?InternalRun@WorkerThread" + SHEARS + "AEAAXXZ": lambda r: 0}),
    case("?InternalRun@WorkerThread" + SHEARS + "AEAAXXZ", "void", [
        running([0]), running([1, 1]), running([0] * 5), running([0] * 6, fast=1), running([0, 0, 1, 0, 0, 0, 0, 1, 0]),
        running([0] * 6, waiting_fibers=1), running([0] * 3, spin=0), running([0] * 5, spin=1, wakes=1)],
         fakes={"?GetNextWorkUnit@WorkerThread" + SHEARS + "AEAAPEAVWorkUnit@23@XZ": look, EXECUTION: body,
                COMPLETION: log("OnCompletion", 1), "?ThreadInit@WorkerThread" + SHEARS + "AEAAXXZ": log("ThreadInit", 1),
                CONDITION: log("condition", 2)}),
    case("?ThreadEnd@WorkerThread" + SHEARS + "AEAAXXZ", "void", [end_thread(p) for p in ([1], [1, 1, 1], [1, 0, 1])]),
    case("?CheckWaitingFibers@WorkerThread" + SHEARS + "AEAA_NXZ", "bool", [
        fibers([0, 0, 0], []), fibers([0, 0, 0], [1, 2]), fibers([0, 1, 0], [1, 2]), fibers([0, 1, 1], [1, 2]),
        fibers([1, 0, 0], [0, 2]), fibers([1, 1, 1], [2, 0, 1], current=1), fibers([0, 0, 1], [0, 1, 2], current=2)],
         fakes={CONDITION: lambda r: (r.m.calls.append(("condition", r.arg(0), r.arg(1))), r.m.u64(r.arg(0)))[1],
                "?WakeUpWorkingForce@Executor" + SHEARS + "AEAAXVTaskAffinity@23@@Z": log("Wake", 2)}),
    case("?ExecuteJob@WorkerThread" + SHEARS + "AEAA_NXZ", "bool", [execute(p, i) for p in ID for i in (0, 1)] + [execute(0, 0, True)],
         fakes={"?GetNextWorkUnit@WorkerThread" + SHEARS + "AEAAPEAVWorkUnit@23@XZ": log("GetNextWorkUnit", 1, lambda r: state["unit"]),
                EXECUTION: body, COMPLETION: log("OnCompletion", 1),
                "?WorkUnitFinished@Scheduler" + SHEARS + "AEAAXPEAVWorkUnit@23@@Z": log("WorkUnitFinished", 2)}),
    *(case(name, "void", inputs, fakes={
        "?RegisterToWorkerThreads@Workload" + SHEARS + "AEAAXVTaskPrionity@23@@Z": log("Register", 2),
        "?AddWorkUnit@Workload" + SHEARS + "AEAAXPEAVWorkUnit@23@@Z": log("AddWorkUnit", 2),
        "?WakeUpWorkingForce@Executor" + SHEARS + "AEAAXVTaskAffinity@23@@Z": woken})
      for name, inputs in (
          ("?Schedule@LonerTask" + SHEARS + "QEAAXXZ", [schedule(p, n) for p in ID for n in (0, 1, 7)]),
          ("?NotifyComingWorkCount@BaseTask" + SHEARS + "QEAAXK@Z", [notify(p, n) for p in (0, 1, 5) for n in (1, 3)]),
          ("?AddToWorkload@BaseTask" + SHEARS + "QEAAXPEAVWorkUnit@23@@Z", [add(p) for p in ID]))),
    case("?Schedule@LTSync" + SHEARS + "QEAAXPEAVLonerTask@23@@Z", "void", [
        sync_schedule(status()), sync_schedule(status(wild=0xFFFF, waiting=3)), sync_schedule(status(wild=2, usage=3), 4),
        sync_schedule(status(usage=3), 4), sync_schedule(status(wild=1, write=4, usage=3), 4),
        sync_schedule(status(wild=1, write=3, read=1, usage=3), 4), sync_schedule(status(wild=1, write=1, usage=1), 4),
        sync_schedule(status(write=2, read=2, usage=2), 4), sync_schedule(status(write=1, usage=1), 4, slots={1: 0xFFFFFFFFFFFFFFFE})],
         fakes={"?Schedule@LonerTask" + SHEARS + "QEAAXXZ": log("Schedule", 1)}),
    case("?EnableBatchMode@LTSync" + SHEARS + "IEAA_N_N@Z", "bool", [
        batch(status(wild=w, write=a, read=b, usage=u, waiting=2), e) for w, a, b in ((0, 0, 0), (3, 5, 2), (0xFFFE, 4, 0), (1, 6, 6))
        for u in range(4) for e in (0, 1)],
         fakes={"?ScheduleBacklog@LTSyncUtils" + SHEARS + "YAKPEAPEAVLonerTask@23@K@Z": log("ScheduleBacklog", 2)}),
    case("?WaitTasksDone@LTSync" + SHEARS + "QEAAGGKW4WaitOnFiberMode@123@@Z", "u16", [
        wait(status(), 0xFFFF, 0), wait(status(), 0xFFFF, 0, event=1), wait(status(3), 0xFFFF, 0), wait(status(3), 0xFFFF, 0, event=1),
        wait(status(3, write=5, read=1), 0xFFFF, 0, in_queue=1), wait(status(3, write=5, read=1), 2, 9),
        wait(status(3, write=5, read=1), 3, 9), wait(status(3), 5, 9), wait(status(3), 7, 9), wait(status(3), 6, 9), wait(status(9), 1, 9),
        wait(status(0xFFFF, write=0x7FFF), 0xFFFF, 0), wait(status(3), 0xFFFF, 0, mode=1), wait(status(3), 2, 4, mode=1)],
         fakes={"?Pop" + NODE_STACK + NODE + "XZ": log("Pop", 1, lambda r: state["free event"]),
                "?Push" + NODE_STACK + "X" + NODE + "@Z": log("Push", 2),
                "?FreeEvent@LTSync" + SHEARS + "CAXPEAVEvent@3@@Z": log("FreeEvent", 1),
                "?GetLocalStorage@Tls@Gear@@AEAAPEAVLocalStorage@2@XZ": log("GetLocalStorage", 0, lambda r: state["storage"]),
                "?CheckWaitingFibers@WorkerThread" + SHEARS + "AEAA_NXZ": ready}),
    case("??1LTSync" + SHEARS + "QEAA@XZ", "void", [lambda w: (allocator(w), [sync(w, status(), 4)])[1]],
         fakes={"?WaitTasksDone@LTSync" + SHEARS + "QEAAGGKW4WaitOnFiberMode@123@@Z": log("WaitTasksDone", 4)}),
]
