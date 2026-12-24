"""P0060, P0062, P0063, P0064: the job system on today's processors."""
import struct

import test_shears as shears
from cpus import COMPUTERS, install
from harness import ROOT, CallFailed
from test_core_thread import FAKES as THREAD_FAKES
from test_core_thread import IMPORTS as THREAD_IMPORTS
from test_core_thread import LOCK, spinning, threads
from test_core_thread import log, platform
from test_core_thread import state as lock_state

SHEARS = "@Shears@Gear@@"
state = shears.state


# --- the computer
def os_model(name):
    return lambda r: state["models"][name](r)


COMPUTER = {n: os_model(n) for n in ("GetProcessAffinityMask", "SetProcessAffinityMask", "SetThreadAffinityMask", "GetSystemInfo",
                                     "Sleep", "GetCurrentProcess", "GetCurrentThread", "GetLogicalProcessorInformationEx",
                                     "GetThreadGroupAffinity")}
COMPUTER |= {"VirtualAlloc": lambda r: r.alloc(r.arg(1)), "VirtualFree": lambda r: r.m.free(r.arg(0)),
             "GetLogicalDriveStringsA": lambda r: 0}


def counting(name):
    def setup(w):
        install(w.m, COMPUTERS[name])
        state["models"] = COMPUTERS[name].models(log=True)
        return [w.alloc(bytes(4)) for _ in range(3)]
    return setup


def fails(call, item):
    try:
        call(item, original=True)
    except CallFailed as e:
        return "UC_ERR" in str(e)
    return False


def changes_process(call):
    return any(c[0] == "SetProcessAffinityMask" for c in call.observed)


def count(amd):
    def check(call):
        for name, c in COMPUTERS.items():
            if name.startswith("AMD") != amd:
                continue
            assert call(counting(name)) == 1
            got = [struct.unpack_from("<I", call.heap, 0x100 + 0x30 * i)[0] for i in range(3)]
            assert got == [len(c.processors), c.cores, c.packages], f"{name}: {got}"
            assert not call.observed, f"{name}: an affinity was changed: {call.observed}"
        if amd:
            call(counting("AMD, 8 cores with SMT"), original=True)
            assert COMPUTERS["AMD, 8 cores with SMT"].process_now == 1, "the original should leave the process one processor"
        else:
            assert fails(call, counting("Intel, 16 cores with SMT")), "the original should crash with 32 processors"
            assert not fails(call, counting("Intel, 8 cores with SMT"))
    return check


# Workers, and whether the game loop's and the renderer's are told to prefer the fast cores.
WORKERS = {"Intel, 1 core": 4, "Intel, 2 cores with SMT": 4, "Intel, 4 cores": 4, "Intel, 8 cores with SMT": 8,
           "Intel, 16 cores with SMT": 16, "Intel, 8P and 16E": 8, "Intel, 2P and 8E": 8, "Intel, 64 cores with SMT": 16,
           "Intel, 8 cores with SMT, held to 4": 8, "Intel, 2 packages of 4 cores": 8, "AMD, 4 cores": 4, "AMD, 8 cores with SMT": 8, "AMD, 2 x 6 cores with SMT": 12,
           "AMD, 2 x 8 cores with SMT": 16, "AMD, 8 x 8 cores with SMT": 16, "AMD, 2 packages of 64 cores with SMT": 16}


def constructed(name, minimum=1, reserved=0):
    def setup(w):
        args = shears.computer(name, reserved, minimum)(w)
        state["plan"] = w.m.recon.exports["?g_workerPlan@@3UWorkerPlan@@A"]
        return args
    return setup


def hardware(call):
    def built(name, **more):
        call(constructed(name, **more))
        at = 0x140  # behind the allocator's table
        workers = struct.unpack_from("<I", call.heap, at + 0x6C)[0]
        affinities = [struct.unpack_from("<I", call.heap, at + 0x70 + 0x30 * i + 0x24)[0] for i in range(workers)]
        plan = bytes(call.globals.get(state["plan"] + i, 0) for i in range(32))
        config = {a: b for a, b in call.globals.items() if 0x182C6B9F0 <= a < 0x182C6BA00}
        assert affinities == list(range(workers))
        assert config.get(0x182C6B9FC) == 2 and config.get(0x182C6B9F8) == 1, "the workers should not be pinned"
        assert not changes_process(call), f"{name}: the process's affinity was changed"
        return workers, list(plan[6:6 + min(workers, 16)]), struct.unpack_from("<Q", plan, 24)[0]

    for name, computer in COMPUTERS.items():
        workers, ideal, fast = built(name)
        assert workers == WORKERS[name], f"{name}: {workers} workers"
        here = {p.number: p for p in computer.processors if p.group == 0 and computer.process >> p.number & 1}
        assert set(ideal) <= set(here), f"{name}: workers on processors the process may not use: {ideal}"
        cores = [here[i].core for i in ideal]
        distinct = min(workers, len({p.core for p in here.values()}))
        assert len(set(cores[:distinct])) == distinct, f"{name}: two workers on a core while another is free: {ideal}"
        if len(here) > 2:
            assert 0 not in ideal[:2], f"{name}: processor 0 for the game loop or the renderer"
        kinds = {p.kind for p in here.values()}
        assert fast == (sum(1 << n for n, p in here.items() if p.kind == 1) if len(kinds) > 1 else 0), f"{name}: {fast:X}"
        if fast:
            assert all(here[i].kind == 1 for i in ideal[:2]), f"{name}: a slow core for the game loop or the renderer"
    ideal = built("AMD, 2 x 8 cores with SMT")[1]
    l3 = {p.number: p.l3 for p in COMPUTERS["AMD, 2 x 8 cores with SMT"].processors}
    assert len({l3[i] for i in ideal[:8]}) == 1, "the first 8 workers should share a cache"
    # -threadcount=N
    assert built("Intel, 8 cores with SMT", minimum=6, reserved=10)[0] == 6
    assert built("Intel, 16 cores with SMT", minimum=32)[0] == 16

    call(constructed("Intel, 8 cores with SMT"), original=True)
    assert changes_process(call), "the original should set the process's affinity"
    for name in ("Intel, 16 cores with SMT", "Intel, 8P and 16E", "AMD, 2 x 8 cores with SMT", "Intel, 64 cores with SMT"):
        assert fails(call, constructed(name)), f"{name}: the original should crash with 32 processors or more"


def vsnprintf(r):
    """Reads the text of the format, as the real one does. Writes nothing, which is enough here."""
    r.cstr(2)
    return 4


# --- workers
def placed(kind, worker=0, fast=0):
    def setup(w):
        plan = w.m.recon.exports["?g_workerPlan@@3UWorkerPlan@@A"]
        w.write(plan, struct.pack("<IH16sxxQ", 4, 1, bytes([2, 4, 6, 0] + [0] * 12), fast))
        va = shears.worker(w)
        w.u64(va + 0x180, w.alloc(bytes(0x24) + struct.pack("<I", worker) + bytes(8)))
        state["api"] = kind
        return [va]
    return setup


SETS = [(0x100 + i, i // 32, i % 32) for i in range(64)]


def cpu_sets(r):
    data = b"".join(struct.pack("<IIIHBBBBBBIQ", 32, 0, i, group, n, n, 0, 0, 0, 0, 0, 0) for i, group, n in SETS)
    r.write(r.arg(2), struct.pack("<I", len(data)))
    if r.arg(1) < len(data):
        return 0
    r.write(r.arg(0), data)
    return 1


def select_sets(r):
    r.m.calls.append(("CpuSets", *struct.unpack(f"<{r.arg(2)}I", r.read(r.arg(1), 4 * r.arg(2)))))
    return 1


def procedure(r):
    if state["api"] == "old":
        return 0
    return {b"GetSystemCpuSetInformation": GET_SETS, b"SetThreadSelectedCpuSets": SELECT_SETS}[r.cstr(1)]


GET_SETS, SELECT_SETS = 0x181CCBA60, 0x181CCBA70  # any two functions of the original, faked


def run_worker(call):
    def ideal():
        return [c[1:] for c in call.observed if c[0] == "Ideal"]
    call(placed("new", 0))
    assert ideal() == [(1, 2)] and call.observed[-1][0].startswith("?InternalRun"), call.observed
    assert not any(c[0] == "CpuSets" for c in call.observed), "all cores are alike"
    call(placed("new", 1, fast=0x3C))
    assert ideal() == [(1, 4)] and ("CpuSets", 0x122, 0x123, 0x124, 0x125) in call.observed, call.observed
    call(placed("new", 2, fast=0x3C))
    assert ideal() == [(1, 6)] and not any(c[0] == "CpuSets" for c in call.observed), "job workers go anywhere"
    call(placed("old", 0, fast=0x3C))
    assert ideal() == [(1, 2)], "before Windows 10"


def ideal_processor(r):
    r.m.calls.append(("Ideal", *struct.unpack("<HB", r.read(r.arg(1), 3))))
    return 1


def affinity(call):
    for mask, wanted in ((-1, []), (1 << 5, [5]), (0xFF, []), (-0x80000000, [31]), (0, [])):
        result = call(threads(affinity=mask, h=0x500))
        assert result == (mask != -1) and [c[2] for c in call.observed if c[0] == "IdealProcessor"] == wanted, call.observed
        assert not any(c[0] == "Affinity" for c in call.observed), "a thread was tied to a processor"


# --- waking
def signalled(call):
    return [c[1] - 0xE000 for c in call.observed if c[0] == "SetEvent"]


def wake(call):
    call(shears.wake(0xFF, [0, 0, 0, 0]))
    assert signalled(call) == [3], "one worker, and not the first"
    call(shears.wake(0xFF, [0, 0, 0, 0]), original=True)
    assert signalled(call) == [0, 1, 2, 3], "the original should wake all"
    call(shears.wake(0x1, [0, 0, 0, 0]))
    assert signalled(call) == [0], "the only one that may run it"
    call(shears.wake(0xFF, [0, 1, 2, 1]))
    assert signalled(call) == [0], "busy workers don't count"
    # Nobody sleeps: all are told to look again.
    call(shears.wake(0xFF, [1, 1, 2]))
    states = [call.heap[a + 0x1A0] for a in worker_addresses(3)]
    assert not signalled(call) and states == [2, 2, 2], states


def worker_addresses(n):
    size = (shears.WORKER + 0x2F) & ~0xF  # as Machine.alloc spaces them
    return [0x100 + size * i for i in range(n)]


def job(pending, sleeping=(0, 0, 0), unit=True):
    """ExecuteJob on worker 0 of 4. `pending`: (tasks left, workers that may run them) of each queue it serves."""
    def setup(w):
        shears.execute(0xFFFFFFFC, 1, none=not unit)(w)
        me = shears.worker(w)
        shears.executor(w, [me] + [shears.worker(w, i + 1, waiting=s) for i, s in enumerate(sleeping)])
        queues = [w.alloc(struct.pack("<II", mask, left) + bytes(0x30)) for left, mask in pending]
        w.u64(me + 0x130, len(queues))
        w.u64(me + 0x140, w.alloc(struct.pack(f"<{len(queues)}Q", *queues)) if queues else 0)
        return [me]
    return setup


def execute(call):
    call(job([]))
    assert not signalled(call), "nothing is left"
    call(job([(0, 0), (0, 0)]))
    assert not signalled(call), "the queues are empty"
    call(job([(3, 0)]))
    assert signalled(call) == [3] and [c[0] for c in call.observed][-2:] == ["Execute", "OnCompletion"], call.observed
    assert [c[0] for c in call.observed].index("SetEvent") < [c[0] for c in call.observed].index("Execute"), "before it starts"
    call(job([(3, 0)], sleeping=(0, 1, 1)))
    assert signalled(call) == [1]
    call(job([(1, 0b110011), (1, 0b001100)]))  # may run on worker 1 or 3; on 0, 2
    assert len(signalled(call)) == 2, "one for each queue"
    call(job([(3, 0)], unit=False))
    assert not signalled(call), "it took nothing: whoever took the last task looks after the rest"


def resume(call):
    def setup(w):
        args = shears.fibers([0, 1, 0], [1, 2])(w)
        shears.executor(w, [args[0]] + [shears.worker(w, i + 1, waiting=0) for i in range(3)])
        return args
    assert call(setup) == 1
    assert signalled(call) == [1, 2, 3], "it goes back to its task, so every other has to look"
    assert any(c[0] == "SwitchToFiber" for c in call.observed)


# --- waiting
def waiting(remaining, after=None, count=0xFFFF, mode=0, run=0, queues=(), thread=0x1234):
    """A wait for `remaining` tasks, which are gone after so many pauses. `queues`: (mask, [whether each task is the
    group's]) of the caller's worker."""
    def setup(w):
        args = shears.wait(shears.status(remaining), count, 0, mode)(w)
        w.u32(w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"] + settings_offset("run_jobs_while_waiting"), run)
        me = shears.worker(w, thread=thread)
        shears.executor(w, [me])
        tasks = []
        for mask, units in queues:
            block = []
            task = shears.task_of(w, mask)
            for mine in units:
                unit = shears.unit_of(w, task, 1)
                w.u64(unit, w.alloc(struct.pack("<QQQ", 0, IS_LONER, shears.COMPLETION)))
                w.u64(unit + 0x38, args[0] if mine else 0x77)
                block.append(unit)
            workload = w.m.u64(task)
            w.u32(workload + 4, len(units))
            state["queue", workload + 0x10] = block
            tasks.append(workload)
        w.u64(me + 0x130, len(tasks))
        w.u64(me + 0x140, w.alloc(struct.pack(f"<{len(tasks)}Q", *tasks)) if tasks else 0)
        state["sync"] = args[0]
        return args
    return setup


IS_LONER = 0x181CCBE40  # a unit's IsLonerTask, faked


def settings_offset(name):
    text = (ROOT / "enhanced/runtime/settings.h").read_text()
    names = [line.split(",")[1].strip() for line in text.splitlines() if line.strip().startswith("X(")]
    return 4 * names.index(name)


def remove(r):
    block = state.get(("queue", r.arg(0)), [])
    return node(r, block.pop(0)) if block else 0


def node(r, unit):
    va = r.alloc(16)
    r.write(va, struct.pack("<QQ", 0, unit))
    return va


def complete(r):
    """The end of a task of the group: one less remains."""
    r.m.calls.append(("OnCompletion", r.arg(0)))
    sync = state["sync"]
    r.write(sync, struct.pack("<Q", r.m.u64(sync) - 1))


def add(r):
    r.m.calls.append(("AddWorkUnit", r.arg(1)))
    state["queue", r.arg(0) + 0x10].append(r.arg(1))


def wait_for_jobs(call):
    assert call(waiting(0)) == 0 and not call.observed
    # Without jobs that end it goes on as the original.
    assert call(waiting(3)) == call(waiting(3), original=True) == 3
    assert "Wait" in [c[0] for c in call.observed]
    ALL = 0xFFFFFFFC
    MANY = 0xFFFFFFC0  # three workers
    assert call(waiting(2, queues=[(MANY, [1, 1])])) == 2 and "Execute" not in [c[0] for c in call.observed], "only if asked for"
    assert call(waiting(2, run=1, queues=[(MANY, [1, 1])])) == 0
    assert [c[0] for c in call.observed].count("Execute") == 2 and "Wait" not in [c[0] for c in call.observed]
    assert call(waiting(1, run=1, queues=[(MANY, [0, 0, 1])])) == 0
    done = [c[0] for c in call.observed]
    assert done.count("Execute") == 1 and done.count("AddWorkUnit") == 2, "others' tasks go back in the queue"
    assert call(waiting(1, run=1, queues=[(ALL, [1])])) == 1 and "Execute" not in [c[0] for c in call.observed], \
        "a queue only one worker serves keeps its order"
    assert call(waiting(2, run=1, queues=[(MANY, [1])])) == 1 and "Wait" in [c[0] for c in call.observed], "one is elsewhere"
    assert call(waiting(1, run=1, queues=[(MANY, [1])], thread=7)) == 1, "the caller isn't a worker"


# --- locks
def lock(call):
    def switches(item, original=False):
        call(item, original)
        return [c[0] for c in call.observed]
    assert not switches(spinning())
    held = dict(locked=1, count=1, owner=7, waiters=0)
    assert "Sleep" not in switches(spinning(after=3, **held)), "the holder let go soon"
    names = switches(spinning(after=40, **held))
    assert names.count("Switch") == 32 and names.count("Sleep") == 8, "a holder that has lost its processor"
    assert switches(spinning(processors=1, after=3, **held)).count("Switch") == 3
    call(spinning(after=3, **held))
    assert struct.unpack_from("<4I", call.heap, 0x108) == (1, 1, 0x1234, 0), "held once, by this thread, and nobody waits"
    assert switches(spinning(after=100, **{**held, "waiters": 1}), original=True).count("Sleep") == 0


def give_way(name):
    def model(r):
        r.m.calls.append((name,))
        n = sum(c[0] in ("Switch", "Sleep") for c in r.m.calls)
        if lock_state.get("lock") and n == lock_state["lock"][1]:
            r.write(lock_state["lock"][0], struct.pack("<I", 0))
        return 1
    return model


def construct(call):
    for given, wanted in ((0, 400), (0xFFFFFFFF, 0x1000), (7, 7)):
        call([bytes(0x30), given])
        assert call.observed[0][2] == wanted, call.observed
    call([bytes(0x30), 0], original=True)
    assert len(call.observed[0]) == 2, "the original should make it without a spin count"


LOCKS = {**THREAD_IMPORTS, "InitializeCriticalSectionAndSpinCount": log("InitCS", 2)}
NODES = {"?InternalRemove@?$LockFreeQueue@PEAVCConstantBufferWrapper@detail@@V?$LockFreeNodeDispenser@PEAVCConstantBufferWrapper"
         "@detail@@@Gear@@@Gear@@AEAAPEAV?$LockFreeNode@PEAVCConstantBufferWrapper@detail@@@2@XZ": remove}
SCHEDULE = {"?RegisterToWorkerThreads@Workload" + SHEARS + "AEAAXVTaskPrionity@23@@Z": lambda r: 0,
            "?AddWorkUnit@Workload" + SHEARS + "AEAAXPEAVWorkUnit@23@@Z": add}


def by_name(name):
    return next(c for c in shears.CASES if c["name"] == name)


def case(name, check, inputs=(), fakes=None, imports=None, **more):
    base = by_name(name)
    return {"name": name, "ret": base["ret"], "check": check, "same": list(inputs), "fakes": {**base["fakes"], **(fakes or {})},
            "imports": {**base["imports"], **(imports or {})}, **more}


CASES = [
    {"name": "?CPUCount@Private@@YA_NPEAK00@Z", "ret": "bool", "check": count(False), "imports": COMPUTER},
    {"name": "?AMDCPUCount@Private@@YA_NPEAK00@Z", "ret": "bool", "check": count(True), "imports": COMPUTER},
    {"name": "??0HardwareInfo" + SHEARS + "AEAA@XZ", "ret": "ptr", "check": hardware,
     "imports": {**shears.IMPORTS, **COMPUTER, "_vsnprintf": vsnprintf}, "fakes": shears.FAKES},
    {"name": "?Run@WorkerThread" + SHEARS + "EEAAXXZ", "ret": "void", "check": run_worker,
     "imports": {**COMPUTER, "SetThreadIdealProcessorEx": ideal_processor, "GetModuleHandleW": lambda r: 1,
                 "GetProcAddress": procedure, "GetCurrentThread": lambda r: 5, "GetCurrentProcess": lambda r: 6},
     "fakes": {"?InternalRun@WorkerThread" + SHEARS + "AEAAXXZ": lambda r: 0, GET_SETS: cpu_sets, SELECT_SETS: select_sets},
     "observe": {"?InternalRun@WorkerThread" + SHEARS + "AEAAXXZ": 1}},
    {"name": "?InternalSetAffinity@Thread@Gear@@MEAA_NXZ", "ret": "bool", "check": affinity, "fakes": THREAD_FAKES,
     "imports": {**THREAD_IMPORTS, "SetThreadIdealProcessor": log("IdealProcessor", 2)}},
    case("?WakeUpWorkingForce@Executor" + SHEARS + "AEAAXVTaskAffinity@23@@Z", wake,
         [shears.wake(0x2, [0, 0, 0]), shears.wake(0xFF, []), shears.wake(0x100, [0, 0]), shears.wake(0xFF, [1, 2, 1])]),
    case("?ExecuteJob@WorkerThread" + SHEARS + "AEAA_NXZ", execute, [shears.execute(p, i) for p in shears.ID for i in (0, 1)]),
    case("?CheckWaitingFibers@WorkerThread" + SHEARS + "AEAA_NXZ", resume,
         [shears.fibers([0, 0, 0], []), shears.fibers([0, 0, 0], [1, 2]), shears.fibers([1, 0, 0], [0, 2])]),
    case("?WaitTasksDone@LTSync" + SHEARS + "QEAAGGKW4WaitOnFiberMode@123@@Z", wait_for_jobs,
         [shears.wait(shears.status(), 0xFFFF, 0, event=1), shears.wait(shears.status(3), 0xFFFF, 0, event=1),
          shears.wait(shears.status(3, write=5, read=1), 2, 9), shears.wait(shears.status(3), 7, 9),
          shears.wait(shears.status(3), 0xFFFF, 0, mode=1)],
         fakes={**NODES, **SCHEDULE, IS_LONER: lambda r: 1, shears.EXECUTION: shears.body, shears.COMPLETION: complete},
         imports={"GetCurrentThreadId": lambda r: 0x1234}),
    {"name": "?Lock@SpinLock@Gear@@QEAAXXZ", "ret": "void", "check": lock, "fakes": THREAD_FAKES,
     "imports": {**THREAD_IMPORTS, "SwitchToThread": give_way("Switch"), "Sleep": give_way("Sleep")},
     "same": [spinning(), spinning(owner=0x1234, locked=1, count=2), spinning(waiters=3)]},
    {"name": "?Construct" + LOCK + "AEAAXK@Z", "ret": "void", "check": construct, "imports": LOCKS,
     "same": [[bytes(0x30), n] for n in (1, 0x1000, 0xFFFFFFFF)]},
]
