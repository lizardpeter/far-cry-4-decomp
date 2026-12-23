"""code/core/thread and Gear's locks, events and threads. Windows is a model: every call is compared, with its arguments.
The low byte of a handle says how often a wait on it times out before it succeeds."""
import struct

LOCK, THREAD = "@AdaptiveLock@Gear@@", "@Thread@Gear@@"
SPIN, EVENT, SEMAPHORE = "@SpinLock@Gear@@", "@Event@Gear@@", "@Semaphore@Gear@@"
CTHREAD, SCHEDULER = "@CThread@Nomad@@", "@CScheduler@@"
TID = 0x1234
NOTHING = 0x1814F19E0  # an empty function
state = {}


def log(name, count, fn=lambda r: 1):
    def model(r):
        args = [r.m.canon(r.arg(i)) for i in range(count)]
        # a pointer into the caller's frame is where the compiler put it
        r.m.calls.append((name, *("stack" if 0x100000 <= a < 0x200000 else a for a in args)))
        return fn(r)
    return model


def wait(r):
    earlier = sum(c[0] == "Wait" and c[1] == r.arg(0) for c in r.m.calls) - 1
    times = r.arg(0) & 0xFF
    return 0xFFFFFFFF if times == 0xFF else 0x102 if earlier < times else 0


def wait_several(r):
    handles = struct.unpack("<2Q", r.read(r.arg(1), 16))
    r.m.calls.append(("handles", *handles))
    return handles[1] >> 4 & 1


def exception(r):
    kind, _, name, tid, flags = struct.unpack("<IIQII", r.read(r.arg(3), 24))
    r.m.calls.append(("name", kind, r.m.cstr(name), tid, flags))
    return 0


def switch(r):
    if state.get("lock") and state["lock"][1] == len([c for c in r.m.calls if c[0] == "Switch"]):
        r.write(state["lock"][0], struct.pack("<I", 0))
    return 1


def affinity_mask(r):
    r.write(r.arg(1), struct.pack("<Q", 0xA5A5000F0))
    r.write(r.arg(2), struct.pack("<Q", 0xFFFFFFFFFF))
    return 1


def sprintf(r):
    text, i = b"", 2
    parts = r.cstr(1).split(b"%")
    text = parts[0]
    for p in parts[1:]:
        text += (r.cstr(i) if p[:1] == b"s" else b"%d" % (r.arg(i) & 0xFFFFFFFF)) + p[1:]
        i += 1
    r.write(r.arg(0), text + b"\0")
    return len(text)


def begin_thread(r):
    r.m.calls.append(("flags", r.arg(4) & 0xFFFFFFFF))
    r.write(r.arg(5), struct.pack("<I", 0x777))
    return state.get("handle", 0xAB00)


IMPORTS = {
    "InitializeCriticalSection": log("InitCS", 1), "InitializeCriticalSectionAndSpinCount": log("InitCS", 2),
    "DeleteCriticalSection": log("DeleteCS", 1), "EnterCriticalSection": log("Enter", 1),
    "LeaveCriticalSection": log("Leave", 1), "TryEnterCriticalSection": log("TryEnter", 1, lambda r: r.arg(0) >> 8 & 1),
    "CreateEventA": log("CreateEvent", 4, lambda r: 0xE000 + 0x100 * len(r.m.calls)), "SetEvent": log("Set", 1),
    "ResetEvent": log("Reset", 1), "CloseHandle": log("Close", 1),
    "CreateSemaphoreA": log("CreateSemaphore", 4, lambda r: 0x5000), "ReleaseSemaphore": log("Release", 3),
    "WaitForSingleObject": log("Wait", 2, wait), "WaitForMultipleObjects": log("WaitSeveral", 4, wait_several),
    "SwitchToThread": log("Switch", 0, switch), "SuspendThread": log("Suspend", 1),
    "ResumeThread": log("Resume", 1, lambda r: max(0, (r.arg(0) & 0xF) - sum(c[0] == "Resume" for c in r.m.calls) + 1)),
    "SetThreadPriority": log("Priority", 2), "SetThreadPriorityBoost": log("Boost", 2),
    "SetThreadAffinityMask": log("Affinity", 2, lambda r: r.arg(1) & 0xFF), "RaiseException": log("Raise", 3, exception),
    "GetVersion": lambda r: state.get("version", 0x23F00206), "GetCurrentProcess": lambda r: 0xFFFFFFFFFFFFFFFF,
    "GetProcessAffinityMask": log("ProcessAffinity", 1, affinity_mask), "sprintf": sprintf,
    "_clearfp": log("_clearfp", 0), "_controlfp": log("_controlfp", 2), "??3@YAXPEAX@Z": lambda r: r.m.free(r.arg(0)),
}
FAKES = {"_beginthreadex": log("_beginthreadex", 4, begin_thread),
         "??0Platform@Gear@@QEAA@XZ": log("Platform", 1, lambda r: r.write(r.arg(0), struct.pack("<II", 2, 6)))}


def given(build, **settings):
    """An input that also sets what the models answer."""
    def setup(w):
        state.clear()
        state.update(settings)
        return build(w)
    return setup


def handle(h):
    return given(lambda w: [w.alloc(struct.pack("<Q", h))])


def with_args(h, *args):
    return given(lambda w: [w.alloc(struct.pack("<Q", h)), *args])


def adaptive(w, va, impl=None):
    w.u64(va, impl or va + 8)


def spin(w, va, locked=0, count=0, owner=0, waiters=0):
    w.u64(va, va + 8)
    w.write(va + 8, struct.pack("<4I", locked, count, owner, waiters))


PLATFORM = "?g_Platform@?1??GetRef@Platform@Gear@@SAAEAV23@XZ@4V23@A"
GUARD = "??_B?1??GetRef@Platform@Gear@@SAAEAV12@XZ@51"


def platform(w, processors=8, known=True):
    w.u32(w.va(GUARD), known)
    w.write(w.va(PLATFORM), struct.pack("<II", processors, processors + 1))


def spinning(processors=8, known=True, after=None, **lock):
    def setup(w):
        state.clear()
        platform(w, processors, known)
        va = w.alloc(bytes(0x20))
        spin(w, va, **lock)
        if after is not None:
            state["lock"] = (va + 8, after)
        return [va]
    return setup


def thread(w, table="??_7Thread@Gear@@6B@", st=0, h=0, affinity=1, priority=0, stack=0x10000, boost=0, name=b"", tid=0x99,
           started=1, size=0x118):
    va = w.alloc(bytes(size))
    w.u64(va, w.va(table))
    w.u32(va + 0x18, tid)
    w.u32(va + 0x60, st)
    spin(w, va + 0x68)
    spin(w, va + 0x88)
    w.write(va + 0xA8, name)
    w.write(va + 0xE8, struct.pack("<QQiiiIBB", 0xE100, 0xE200, 0, priority, affinity & 0xFFFFFFFF if affinity >= 0 else affinity,
                                   stack, boost, started))
    w.u64(va + 0x110, h)
    return va


def threads(*args, settings=None, enable=2, **options):
    def setup(w):
        state.clear()
        state.update(settings or {})
        w.u32(0x182C6BA10, enable)  # THREAD_NAME_ENABLE
        return [thread(w, **options), *args]
    return setup


NOMAD = "??_7CThread@Nomad@@6B@"


def nomad(*args, **options):
    return threads(*args, table=NOMAD, **options)


def start(affinity, priority, stack, floats=0, **options):
    def setup(w):
        w.u8(w.va("?m_enableFloatExceptions" + CTHREAD + "0_NA"), floats)
        return nomad(affinity, priority, stack, **options)(w)
    return setup


def cores(detected, known=True):
    def setup(w):
        platform(w, 12, known)
        w.u32(w.va("?m_nbDetectedCores" + CTHREAD + "0JA"), detected)
        return []
    return setup


def affinity_of(n):
    def setup(w):
        w.u32(w.va(GUARD), 1)
        w.write(w.va(PLATFORM), struct.pack("<II", 0, n))
        return [0]
    return setup


def hardware(count, per_core):
    """What HardwareInfo::BuildStructure makes of a computer."""
    def setup(w):
        info = w.va("?g_ControlObjBuffer@Shears@Gear@@3PAEA") + 0x4B0
        w.u32(info + 8, count // per_core + 1)
        w.u32(info + 0x6C, count)
        for i in range(count):
            w.u16(info + 0x90 + 0x30 * i, i // per_core | i % per_core << 8)
        if count < 32:
            w.u16(info + 0x90 + 0x30 * count, count // per_core)
        w.write(info + 0x670, struct.pack("<II", 0, 1))
        w.u32(w.va("?m_affinityAll@TaskAffinity@Shears@Gear@@2V123@A"), (1 << count) - 1)
        # as its dynamic initialiser, which doesn't run here, leaves it
        w.write(w.va("?ms_prionities@CThread@Nomad@@0PAVTaskPrionity@Shears@Gear@@A"), b"\xFF" * 36)
        return []
    return setup


# --- tasks
def synch(w, locked=True, base=0):
    va = base or w.alloc(bytes(0x40 if locked else 0x10))
    w.u64(va, w.va("??_7CTaskSynchLock@@6B@" if locked else "??_7CTaskSynch@@6B@"))
    if locked:
        adaptive(w, va + 0x10)
    return va


def task(w, auto=0, with_synch=None, table=None):
    if table is None:  # ITask's, with an Execute
        table = w.alloc(struct.pack("<QQ", w.va("??_EITask@@UEAAPEAXI@Z"), NOTHING))
    va = w.alloc(struct.pack("<QIIQQQQ", table, 1, 0, 0xD000, auto, with_synch or 0, TID))
    return va


def scheduler(w, threads=0, tasks=(), waiters=0, exit_after=0, broadcast=0):
    va = w.alloc(bytes(0x120))
    for i in range(3):
        w.write(va + 0x20 * i, struct.pack("<QQQ", va + 0x20 * i, va + 0x20 * i, 0))
    w.u64(va + 0x60, 0xE100 + exit_after)
    adaptive(w, va + 0x68)
    w.write(va + 0x98, struct.pack("<QQIIQ", 0xE200, 0xE300 | (0 if broadcast else 0x10), waiters, 0, va + 0x68))
    pointers = []
    for i in range(threads):
        t = thread(w, "??_7CSchedulerThread" + SCHEDULER + "6B@", size=0x128, h=0xA000 + 0x100 * i, started=1)
        w.write(t + 0x118, struct.pack("<QQ", va, 0xF000 + 0x100 * i))
        pointers.append(t)
    if threads:
        w.write(va + 0xB8, w.vector([struct.pack("<Q", p) for p in pointers]))
    w.u32(va + 0xC8, threads)
    synch(w, base=va + 0xD0)
    synch(w, False, base=va + 0x110)
    for priority, t in tasks:
        head = va + 0x20 * priority
        last = w.m.u64(head)
        node = w.alloc(struct.pack("<QQQ", last, head, t))
        w.u64(last + 8, node)
        w.u64(head, node)
        w.u64(head + 0x10, w.m.u64(head + 0x10) + 1)
    return va


def pop(*priorities):
    return given(lambda w: [scheduler(w, tasks=[(p, 0x1000 + i) for i, p in enumerate(priorities)])])


def schedule(priority, auto, own, waiters, queued=0):
    def build(w):
        s = scheduler(w, waiters=waiters, tasks=[(priority, 0x1000 + i) for i in range(queued)])
        return [s, task(w, auto, synch(w) if own else None), priority, synch(w) if own else 0]
    return given(build)


def main_loop(kinds, waiters, exit_after, broadcast):
    def build(w):
        locks = {0: synch(w), 1: synch(w, False)}
        s = scheduler(w, waiters=waiters, exit_after=exit_after, broadcast=broadcast,
                      tasks=[(p, task(w, auto, locks[auto])) for p, auto in kinds])
        return [s, w.alloc(struct.pack("<Q", 0xE400))]
    return given(build)


def running(w):
    s = scheduler(w)
    t = w.alloc(bytes(0x128))
    w.write(t + 0x118, struct.pack("<QQ", s, 0xE400))
    return [t]


def create(count, name, handles=0xAB00):
    def build(w):
        params = w.alloc(b"".join(struct.pack("<II", i + 1, [0, 0x8000, 0x10000][i % 3]) for i in range(count)) or 8)
        w.u32(w.va("gs_nScheduler"), 3)
        w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), 1)
        return [w.alloc(b"\xCC" * 0x120), params, count, w.cstr(name) if name else 0]
    return given(build, handle=handles)


def case(name, ret, inputs, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS, "fakes": FAKES, **more}


HANDLES = [handle(h) for h in (0x100, 0x101, 0x102, 0x2FF)]
STARTS = [threads(1, st=s, h=h, affinity=a, priority=p, boost=b, name=n, stack=0x4000) for s in range(5) for h in (0, 0x503)
          for a, p, b, n in ((1, 0, 0, b""), (4, 2, 1, b"Streaming"), (-1, -1, 1, b"x"))]
HARDWARE = [(1, 1), (2, 2), (2, 1), (4, 2), (4, 1), (6, 2), (8, 2), (3, 1), (12, 2), (16, 2), (24, 2), (31, 1)]
TASKS = [[], [(0, 0)], [(0, 1)], [(2, 0), (0, 0), (1, 1), (0, 1)]]
CASES = [
    case("?Construct" + LOCK + "AEAAXK@Z", "void", [[bytes(0x30), n] for n in (0, 1, 0x1000, 0xFFFFFFFE, 0xFFFFFFFF)]),
    case("??0" + LOCK[1:] + "QEAA@XZ", "ptr", [[bytes(0x30)]]),
    *(case(f"{f}{LOCK[f.startswith('??'):]}{t}", r, [handle(0x100), handle(0x240)])
      for f, t, r in (("??1", "QEAA@XZ", "void"), ("?Lock", "QEAAXXZ", "void"), ("?Unlock", "QEAAXXZ", "void"),
                      ("?TryLock", "QEAA_NXZ", "bool"))),
    case("??0" + EVENT[1:] + "QEAA@_N0@Z", "ptr", [[bytes(8), a, b] for a in (0, 1) for b in (0, 1)]),
    *(case(f"{f}{EVENT[f.startswith('??'):]}{t}", r, HANDLES)
      for f, t, r in (("??1", "QEAA@XZ", "void"), ("?SetDone", "QEAAXXZ", "void"), ("?Reset", "QEAAXXZ", "void"),
                      ("?WaitUntilDone", "QEAAXXZ", "void"), ("?TryWait", "QEAA_NXZ", "bool"))),
    case("?WaitWithTimeout" + EVENT + "QEAA_NK@Z", "bool", [with_args(h, t) for h in (0x100, 0x101, 0x102, 0x1FF)
                                                          for t in (0, 5, 0xFFFFFFFF)]),
    case("?WaitSpecific@Gear@@YA_NAEAVEvent@1@0@Z", "bool", [
        given(lambda w, h=h: [w.alloc(struct.pack("<Q", 0x700)), w.alloc(struct.pack("<Q", h))]) for h in (0x800, 0x810)]),
    case("??0" + SEMAPHORE[1:] + "QEAA@KK@Z", "ptr", [[bytes(8), 0, 1], [bytes(8), 3, 0x7FFFFFFF]]),
    *(case(f"{f}{SEMAPHORE[f.startswith('??'):]}{t}", "void", HANDLES[:2])
      for f, t in (("??1", "QEAA@XZ"), ("?Lock", "QEAAXXZ"), ("?Unlock", "QEAAXXZ"))),
    case("??0" + SPIN[1:] + "QEAA@XZ", "ptr", [[b"\xCC" * 0x20]]),
    case("??1" + SPIN[1:] + "QEAA@XZ", "void", [[b"\xCC" * 0x20]]),
    case("?Lock" + SPIN + "QEAAXXZ", "void", [
        spinning(), spinning(owner=TID, locked=1, count=2), spinning(waiters=3),
        *(spinning(locked=1, count=1, owner=7, waiters=n, after=k, processors=p, known=known)
          for n, p, known in ((1, 8, True), (4, 8, True), (0, 1, True), (2, 8, False)) for k in (1, 3))]),
    *(case(f"{f}{SPIN}{t}", r, [spinning(locked=l, count=c, owner=o) for l, c, o in
                                ((0, 0, 0), (1, 1, TID), (1, 3, TID), (1, 1, 7), (1, 0, 0))])
      for f, t, r in (("?Unlock", "QEAAXXZ", "void"), ("?TryLock", "QEAA_NXZ", "bool"))),

    case("??0" + THREAD[1:] + "QEAA@XZ", "ptr", [given(lambda w: [w.alloc(b"\xCC" * 0x118)])]),
    case("??1" + THREAD[1:] + "UEAA@XZ", "void", [threads(st=s, h=h, started=b) for s in (0, 2) for h in (0, 0x500) for b in (0, 1)]),
    case("?Reset" + THREAD + "IEAAXXZ", "void", [threads(st=2, h=h) for h in (0, 0x500)]),
    case("?InternalSetAffinity" + THREAD + "MEAA_NXZ", "bool", [
        threads(affinity=a, h=h, settings={"version": v}) for a in (-1, 1, 2, 0x100, -0x80000000) for h in (0, 0x500)
        for v in (0x23F00206, 0x7FFFFFFF, 0x80000000)]),
    case("?InternalSetThreadName" + THREAD + "MEAAXXZ", "void", [
        threads(name=n, h=h, enable=e) for n in (b"", b"Render") for h in (0, 0x500) for e in (0, 1, 2)]),
    case("?InternalSetPriority" + THREAD + "MEAAXXZ", "void", [threads(priority=p, h=h) for p in (0, 2, -15) for h in (0, 0x500)]),
    case("?InternalSetPriorityBoost" + THREAD + "MEAAXXZ", "void", [threads(boost=b, h=h) for b in (0, 1) for h in (0, 0x500)]),
    case("?InternalGetAffinity" + THREAD + "UEBAHXZ", "u32", [threads()]),
    case("?BlockUntilStopped" + THREAD + "UEAA_NK@Z", "bool", [threads(t, h=h) for t in (0, 7) for h in (0, 0x500, 0x501, 0x5FF)]),
    case("?Pause" + THREAD + "UEAAXXZ", "void", [threads(st=s, h=0x500, tid=t) for s in range(5) for t in (0x99, TID)]),
    case("?Resume" + THREAD + "UEAA_N_N@Z", "bool", [threads(f, st=s, h=0x500 + n) for f in (0, 1) for s in (0, 2, 3, 4) for n in range(4)]),
    case("?InternalStart" + THREAD + "MEAA_N_N@Z", "bool", STARTS + [threads(0, settings={"handle": 0}, h=h) for h in (0, 0x500)]),
    case("?ThreadRunCallback@ThreadAccessor@Gear@@SAIPEAX@Z", "u32", [threads(name=b"Me", h=0x500)],
         fakes={**FAKES, "?ThreadEntryPoint@ThreadBase@Gear@@IEAAXPEAVThread@2@PEAVLocalStorage@2@PEAX@Z": log("Entry", 4)}),

    case("?Wait@CEvent@Nomad@@QEAA_NK@Z", "bool", [with_args(h, 5) for h in (0x100, 0x101, 0x102)]),
    case("?Start" + CTHREAD + "QEAA_NJW4EThreadPriority@12@K@Z", "bool", [
        start(a, p, s, f) for a in (0xFFFFFFFF, 1, 0x80000000) for p, s, f in ((0, 0, 0), (2, 0x4000, 1), (0xFFFFFFFE, 0x10000, 0))]),
    case("?GetAffinityMask" + CTHREAD + "UEAAHXZ", "u32", [affinity_of(n) for n in (1, 4, 16, 31, 32, 33)]),
    case("?HwNbCore" + CTHREAD + "SAJXZ", "u32", [cores(d, k) for d in (0xFFFFFFFF, 0, 4) for k in (True, False)]),
    case("?InitPrionities" + CTHREAD + "SAXXZ", "void", [hardware(*h) for h in HARDWARE]),
    case("?BlockUntilStarted" + CTHREAD + "UEAA_NK@Z", "bool", [nomad(5)]),
    case("?BlockUntilStopped" + CTHREAD + "UEAA_NK@Z", "bool", [nomad(5, h=h) for h in (0, 0x501)]),
    case("?WaitUntilStopped" + CTHREAD + "QEAA_NK@Z", "bool", [nomad(t, h=0x501) for t in (0, 1, 50)]),
    case("?IsStopped" + CTHREAD + "QEBA_NXZ", "bool", [nomad(h=h) for h in (0, 0x500, 0x501)]),
    case("?SetPriority" + CTHREAD + "QEAAXW4EThreadPriority@12@@Z", "void", [nomad(p, st=s, h=0x500) for p in (2, 0xFFFFFFF1) for s in (0, 2)]),
    case("?GetCurrentId" + CTHREAD + "SAKXZ", "u32", [[]]),
    case("?Pause" + CTHREAD + "UEAAXXZ", "void", [nomad(st=2, h=0x500)]),
    case("?Resume" + CTHREAD + "UEAA_N_N@Z", "bool", [nomad(f, st=3, h=0x503) for f in (0, 1)]),
    case("?InternalGetAffinity" + CTHREAD + "MEBAHXZ", "u32", [nomad()]),
    case("?InternalSetPriority" + CTHREAD + "MEAAXXZ", "void", [nomad(priority=2, h=0x500)]),
    case("?InternalSetPriorityBoost" + CTHREAD + "MEAAXXZ", "void", [nomad(h=0x500)]),
    case("?InternalSetAffinity" + CTHREAD + "MEAA_NXZ", "bool", [nomad(h=0x500, affinity=4)]),
    case("?InternalStart" + CTHREAD + "MEAA_N_N@Z", "bool", [nomad(1, affinity=4)]),
    case("?InternalSetThreadName" + CTHREAD + "MEAAXXZ", "void", [nomad(h=0x500, name=b"Loader")]),

    case("??0ITask@@QEAA@_N@Z", "ptr", [given(lambda w, a=a: [w.alloc(b"\xCC" * 0x30), a]) for a in (0, 1)]),
    case("??1ITask@@UEAA@XZ", "void", [given(lambda w: [task(w)]), given(lambda w: [task(w, 0, synch(w))])]),
    case("?Synch@ITask@@QEAAXXZ", "void", [given(lambda w: [task(w)])]),
    *(case(f"?{f}@CTaskSynchLock@@UEAAXXZ", "void", [given(lambda w: [synch(w)])]) for f in ("Lock", "Unlock")),
    case("??0CScheduler@@QEAA@PEAUThreadCreationParam@0@HPEBD@Z", "ptr", [
        create(n, name) for n in (0, 1, 3) for name in (None, "Shader", "x" * 70)] + [create(1, "Failed", 0)]),
    case("??1CScheduler@@QEAA@XZ", "void", [
        given(lambda w, n=n, k=k: [scheduler(w, threads=n, waiters=k, tasks=[(0, 1), (1, 2), (1, 3)][:n])])
        for n in (0, 1, 3) for k in (0, 2)]),
    case("?ScheduleTask" + SCHEDULER + "QEAAXPEAVITask@@HPEAVCTaskSynch@@@Z", "void", [
        schedule(p, auto, own, n, q) for p in range(3) for auto in (0, 1) for own in (0, 1) for n, q in ((0, 0), (1, 2))]),
    case("?PopNextTask" + SCHEDULER + "AEAAPEAVITask@@XZ", "ptr", [pop(), pop(0), pop(2), pop(1, 0, 1), pop(2, 2, 1, 1)]),
    case("?Main" + SCHEDULER + "AEAAXAEAVCEvent@Nomad@@@Z", "void", [
        main_loop(k, n, e, b) for k in TASKS for n, e, b in ((0, 0, 0), (0, 2, 0), (0, 2, 1), (1, 2, 1))],
         fakes={NOTHING: lambda r: r.m.calls.append(("Execute", r.arg(0), r.m.u64(r.arg(0) + 8) & 0xFFFFFFFF))}),
    case("?Run@CSchedulerThread" + SCHEDULER + "UEAAXXZ", "void", [given(running)]),
]
