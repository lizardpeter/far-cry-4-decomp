"""Allocator startup and the callbacks it registers with the C runtime."""
from test_core_thread import NOTHING, log

FRAME = "?m_critFrame@CMemFrameHeap@@0VCCritSection@@A"
INIT = "?Init@CMemMng@@SAXXZ"
LOW = "?Init@MemMngLowLevelAlloc@@YAXXZ"
BUCKET = "?Init@MemMngBucketAllocator@@SAXXZ"
GUARD = "?$S3@?4?" + INIT + "@4IA"
LOW_GUARD = "?$S18@?1?" + LOW + "@4IA"
COUNTERS = "?counters@?4?" + INIT + "@4UMemCounts@2@A"
LOCKS = {name: f"?{name}@?4?{INIT}@4VCCritSection@@A" for name in ("csMemMng", "csMemMngBucket", "csMemMngFrame")}
LOCKS["s_sc"] = "?s_sc@?1?" + LOW + "@4VCCritSection@@A"
CB = "?g_CbLockFunction@RunTimeConfig@Gear@@0P6AXXZEA"
OBSERVE = {"?Construct@AdaptiveLock@Gear@@AEAAXK@Z": 2, "atexit": 1}
MODELS = {"atexit": lambda r: 0, NOTHING: log("config lock", 0)}
LOCK_IMPORTS = {"InitializeCriticalSection": log("init", 1), "DeleteCriticalSection": log("delete", 1)}


def before_boot(mask, callback, already=False):
    def setup(w):
        w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), already)
        w.u64(w.va(CB), NOTHING if callback else 0)
        w.u32(w.va(GUARD), mask)
        # A pre-existing counter block must retain the statistics the constructor would reset.
        w.write(w.va(COUNTERS), b"\xCD" * 0x510)
        return []
    return setup


def before_low(warm):
    def setup(w):
        w.u32(w.va(LOW_GUARD), warm)
        if warm:
            lock = w.va(LOCKS["s_sc"])
            w.u64(lock, lock + 8)
        w.u64(w.va("?dlCS@MemMngLowLevelAlloc@@3PEAVCCritSection@@EA"), 0xCC00)
        return []
    return setup


def shutdown(name, seed):
    def setup(w):
        w.u8(w.va("?m_bInitialized@CMemMng@@0_NA"), 1)
        w.u64(w.va("?g_MemUsageStat@@3PEAUMemCounts@CMemMng@@EA"), w.va(COUNTERS))
        if name == "counters":
            for i in range(17):
                w.u64(w.va(COUNTERS) + 0x48 * i + 0x18, seed + i * 0x100)
        elif name in LOCKS:
            w.u64(w.va(LOCKS[name]), seed)
        return []
    return setup


def callback(name):
    return "??__F" + name + ("@?1?" + LOW if name == "s_sc" else "@?4?" + INIT) + "@YAXXZ"


def frame_lock(value):
    def setup(w):
        w.u64(w.va(FRAME), value)
        return []
    return setup


CASES = [
    {"name": "??__E" + FRAME + "@@YAXXZ", "ret": "void", "inputs": [frame_lock(0), frame_lock(0x123456780000)],
     "imports": LOCK_IMPORTS, "fakes": MODELS, "observe": OBSERVE},
    {"name": "??__F" + FRAME + "@@YAXXZ", "ret": "void", "inputs": [frame_lock(0x1000), frame_lock(0x123456780000)],
     "imports": LOCK_IMPORTS},
    # Exercise all combinations of the five independent guard bits. The bucket bootstrap has its own test.
    {"name": INIT, "ret": "void", "inputs": [before_boot(m, b) for m in range(32) for b in (0, 1)] + [before_boot(0, 1, True)],
     "imports": LOCK_IMPORTS, "fakes": {**MODELS, BUCKET: log("buckets", 0)}, "observe": {**OBSERVE, LOW: 0}},
    {"name": LOW, "ret": "void", "inputs": [before_low(0), before_low(1)], "imports": LOCK_IMPORTS, "fakes": MODELS, "observe": OBSERVE},
    *({"name": callback(n), "ret": "void", "inputs": [shutdown(n, s) for s in (0x1000, 0x123456780000)],
       "imports": LOCK_IMPORTS} for n in (*LOCKS, "counters", "autoShutdownMemMng"))
]
