"""code/engineservices/job, and the parts of Shears (Gear's job system) that are reconstructed."""
import struct

from test_core_thread import FAKES, IMPORTS, NOTHING, given, log

SHEARS = "@Shears@Gear@@"
SCHEDULE = "?Schedule@LTSync" + SHEARS + "QEAAXPEAVLonerTask@23@@Z"
BATCH = "?EnableBatchMode@LTSync" + SHEARS + "IEAA_N_N@Z"
FORMAT = "?Format@?$GearBasicString@DV?$TagMarker@$0A@@Gear@@VGearDefaultContainerInterface@2@@Gear@@QEAAXPEBDZZ"
YIELD = "?YieldCPU@System@Gear@@YAXXZ"
CONTROL = "?g_ControlObjBuffer@Shears@Gear@@3PAEA"
CONFIG = 0x182C6B840
AFFINITIES = ["All", "First", "AllButFirst", "LastOne", "Local", "Satellite"]
SIZES = {}


def status(running, waits=0, written=0, read=0, usage=0):
    return running | waits << 16 | (written | read << 15 | usage << 30) << 32


def sync(w, *args):
    return w.alloc(struct.pack("<QQQQQ", status(*args), 0, 0, 0, 0))


def yielding(r):
    """Tasks finish while the caller waits."""
    va, step = SIZES["wait"]
    if len(r.m.calls) < 20:
        value = struct.unpack("<Q", r.read(va, 8))[0]
        r.write(va, struct.pack("<Q", value - step))
    return 1


def counting(*args):
    def setup(w):
        va = sync(w, *args)
        SIZES["wait"] = (va, 1)
        return [va, 0x9000]
    return setup


def allocator(w):
    w.u64(CONFIG + 0x178, w.va("?g_gearAllocator@@3UExternalAllocator@Gear@@A"))
    w.u64(w.va("?g_gearAllocator@@3UExternalAllocator@Gear@@A"), 0x18001D470)  # CMemMng::NMalloc


def group(size, backlog):
    def setup(w):
        allocator(w)
        return [w.alloc(b"\xCC" * size), backlog]
    return setup


def info(w):
    return w.va(CONTROL) + 0x4B0


def hardware(cores, per_core, gpus=1, spus=0, reserved=0, minimum=1):
    def setup(w):
        w.write(CONFIG + 0x1AC, struct.pack("<II", reserved, minimum))
        va = w.alloc(bytes(0x700))
        w.write(va + 0x670, struct.pack("<8I", spus, gpus, 0, 0, 0, 0, per_core, cores))
        return [va]
    return setup


COMPUTERS = [(1, 1), (2, 1), (2, 2), (3, 1), (4, 2), (8, 2), (12, 2), (6, 4), (31, 1), (33, 1), (16, 2), (24, 2), (64, 2)]


def threads(ids, arg=None, gpus=1, spus=0):
    """A HardwareInfo with those thread ids, and a TaskAffinity."""
    def setup(w):
        w.u32(info(w) + 0x6C, len(ids) - gpus - spus)
        for i, v in enumerate(ids):
            w.u16(info(w) + 0x90 + 0x30 * i, v)
        w.write(info(w) + 0x670, struct.pack("<II", spus, gpus))
        return [] if arg is None else [w.alloc(struct.pack("<I", 0xF0)), arg]
    return setup


IDS = [[0, 1], [0, 0x100, 1, 0x101, 2], [0, 1, 2, 3, 4], [5, 6, 7], [0, 0x100, 1, 0x101, 1]]


def worker(state):
    def build(w):
        va = w.alloc(bytes(0x1F0))
        w.u64(va, w.va("??_7Thread@Gear@@6B@"))
        w.u64(va + 0x110, 0x500)
        w.u32(va + 0x1A0, state)
        w.u64(va + 0x1A8, 0x700)
        return [va]
    return given(build)


def job(flags=0, base=0x7000):
    def setup(w):
        va = w.alloc(bytes(0x400))
        w.write(va, struct.pack("<QQQQQQQQ", w.va("??_7CJob@@6B@"), base, 0, 0, 0, flags, 0, 0))
        SIZES["wait"] = (va + 0x28, 1)
        return [va]
    return setup


def jobs(count, batch):
    def setup(w):
        first = w.alloc(b"".join(struct.pack("<Q", 0x9000 + i) for i in range(count)) or 8)
        return [sync(w, 0), first, first + 8 * count, batch]
    return setup


def services(mode):
    def setup(w):
        w.u64(w.va("?ms_instance@CEngineServices@@1PEAV1@EA"), w.alloc(bytes(0xD0) + struct.pack("<I", mode)))
        return []
    return setup


def format_call(r):
    text, values = r.cstr(1), [r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFFFFFFFF]
    r.m.calls.append(("Format", r.arg(0), text, *values[:text.count(b"%d")]))
    return 0


def case(name, ret, inputs, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "imports": IMPORTS, "fakes": FAKES, **more}


STATUSES = [(0,), (1,), (0xFFFF, 0xFFFF, 0, 0, 3), (0, 3, 5, 2, 1), (4, 3, 5, 9, 2), (2, 0, 0x7FFF, 0x7FFF), (0, 0, 1, 0x7FFF)]
CASES = [
    case("?GetRemainingTaskCount@LTSync" + SHEARS + "QEAAKXZ", "u32", [lambda w, s=s: [sync(w, *s)] for s in STATUSES]),
    case("?AreAllTaskDone@LTSync" + SHEARS + "QEAA_NXZ", "bool", [lambda w, s=s: [sync(w, *s)] for s in STATUSES]),
    case("??0LTSync" + SHEARS + "QEAA@K@Z", "ptr", [group(0x28, n) for n in (0, 1, 100)]),
    case("?ShearsSafeSchedule@@YAXAEAVLTSync@Shears@Gear@@PEAVLonerTask@23@@Z", "void",
         [counting(n) for n in (0, 0x7FFE, 0x7FFF, 0x8003)] + [counting(0x7FF0, 0, 0x20, 0x10)],
         fakes={SCHEDULE: log("Schedule", 2), YIELD: log("Yield", 0, yielding)}),
    case("?SetAffinity@TaskAffinity" + SHEARS + "QEAAXG@Z", "void", [threads(i, v) for i in IDS for v in (0, 1, 2, 0x100, 0x101, 9)]),
    case("?RemoveAffinity@TaskAffinity" + SHEARS + "QEAAXG@Z", "void", [threads(i, v) for i in IDS + [[4, 0, 0, 0, 0, 5, 6]]
                                                                        for v in (0, 1, 2, 4, 5, 6, 0x101, 9)]),
    case("?InitDefaultAffinity@TaskAffinity" + SHEARS + "CAXXZ", "void", [threads(i) for i in IDS]
         + [threads([0, 1, 2, 3, 0x103, 4], spus=2), threads(list(range(16)) + [16]), threads([0, 1])]),
    case("?BuildStructure@HardwareInfo" + SHEARS + "AEAAXXZ", "void", [hardware(*c) for c in COMPUTERS] + [
        hardware(4, 1, 0), hardware(4, 1, 2, 3), hardware(1, 2, 1, 1), hardware(4, 2, reserved=2), hardware(4, 1, reserved=4),
        hardware(4, 1, reserved=4, minimum=0),
        hardware(4, 1, reserved=9, minimum=6), hardware(8, 2, reserved=12, minimum=4)], fakes={FORMAT: format_call}),
    case("?Terminate@WorkerThread" + SHEARS + "AEAAXXZ", "void", [worker(s) for s in range(3)]),
    case("?WaitForJob@WorkerThread" + SHEARS + "AEAAXXZ", "void", [worker(s) for s in range(3)]),

    case("??0CJob@@QEAA@XZ", "ptr", [[b"\xCC" * 0x400]]),
    case("??1CJob@@UEAA@XZ", "void", [job(), job(1), job(3), job(2)], fakes={YIELD: log("Yield", 0, yielding)}),
    case("?Init@CJob@@QEAAXPEAV?$TaskExecutorLocal@H@Shears@Gear@@PEBD@Z", "void", [lambda w: [*job()(w), 0x1234, 0]]),
    case("?UpdateCode@CJob@@QEAAXPEAV?$TaskExecutorLocal@H@Shears@Gear@@@Z", "void", [
        lambda w, v=v: [*job()(w), v] for v in (0x7000, 0x7100, 0)]),
    case("?BeginRegisterStreams@CJob@@QEAAAEAVCJobStreams@@XZ", "ptr", [job()], observe={"?Reset@CJobStreams@@QEAAXXZ": 1}),
    case("?ExecPrivate@CJob@@QEAAXP6AXAEAVStreamSplitter@@@Z@Z", "void", [lambda w: [*job()(w), NOTHING]],
         fakes={NOTHING: lambda r: r.m.calls.append(("job", r.m.u64(r.arg(0))))}),
    case("??0CJobListSync@@QEAA@K@Z", "ptr", [group(0x28, n) for n in (0, 9)]),
    case("??0CJobListSyncWithCollector@@QEAA@K@Z", "ptr", [group(0x8040, 5)]),
    case("?ScheduleJob@CJobListSync@@QEAAXPEAVCJob@@@Z", "void", [lambda w: [sync(w, 0), 0x9000]], fakes={SCHEDULE: log("Schedule", 2)}),
    case("?ScheduleJobs@CJobListSync@@QEAAXPEAPEAVCJob@@0_N@Z", "void", [jobs(n, b) for n in (0, 1, 3) for b in (0, 1)],
         fakes={SCHEDULE: log("Schedule", 2), BATCH: lambda r: r.m.calls.append(("Batch", r.arg(0), r.arg(1) & 0xFF))}),
    case("?GetPreferedFiberWaitMode@CJobListSync@@SA?AW4WaitOnFiberMode@LTSync@Shears@Gear@@XZ", "u32", [services(m) for m in (0, 1)]),
]
