"""Deleting destructors, with and without releasing the object's storage."""
from serialization_common import HEAP, REAL
from test_core_xml_node import HEAP as XML_HEAP, TREES, make, parser
from test_engineservices_job import YIELD, job, log, yielding
from test_engineservices_timer import timer


def parsing(error, refs, flag):
    def setup(w):
        p = parser(w, error)
        if error is not None:
            w.u32(w.m.u64(p + 8), refs)
        return [p, flag]
    return setup


def clock(flag, derived):
    def setup(w):
        p = timer(w)
        if derived:
            w.u64(p, w.alloc(8))
        return [p, flag]
    return setup


CASES = [
    {"name": "??_GCXmlNode@@UEAAPEAXI@Z", "ret": "ptr", "fakes": XML_HEAP, "inputs": [
        lambda w, t=t, f=f, n=n: [make(w, t, room=n), f] for t in TREES[:5] for f in (0, 1) for n in (0, 3)]},
    {"name": "??_GXmlParser@@UEAAPEAXI@Z", "ret": "ptr", "fakes": HEAP, "real": REAL, "inputs": [
        parsing(s, n, f) for s in (None, b"", b"bad xml") for n in (1, 2) for f in (0, 1)]},
    {"name": "??_GCTimer@@MEAAPEAXI@Z", "ret": "ptr", "inputs": [
        clock(f, derived) for f in (0, 1) for derived in (False, True)]},
    {"name": "??_GCJob@@UEAAPEAXI@Z", "ret": "ptr", "fakes": {YIELD: log("Yield", 0, yielding)}, "inputs": [
        lambda w, f=f, s=s: [*job(s)(w), f] for s in range(4) for f in (0, 1)]},
]


# The Buffer's storage and data have separate pools. Verify both pool identities and the order of frees.
DATA_POOL = "?s_pDataBufferPool@Buffer@rdv@@1PEAV?$FixedSizeMemoryPool@$0EAA@$0CA@@2@EA"
FREE_DATA = "?Free@?$FixedSizeMemoryPool@$0EAA@$0CA@@rdv@@QEAAXPEAX@Z"
FREE_BUFFER = "?Free@?$FixedSizeMemoryPool@$0CA@$0CA@@rdv@@QEAAXPEAX@Z"
FREE = "?DoFree@CMemMngPrivate@@YAXPEAX@Z"


def release_pool(r):
    return r.m.free(r.arg(1))


def buffer(size, flag):
    def setup(w):
        w.u64(w.va("_Buffer_Pool"), w.alloc(0x30))
        w.u64(w.va(DATA_POOL), w.alloc(0x30))
        p = w.alloc(0x20)
        w.u64(p, w.va("??_7Buffer@rdv@@6B@"))
        w.u32(p + 8, 1)
        if size:
            w.u64(p + 0x10, w.alloc(b"\x5A" * max(1024, size)))
            w.u32(p + 0x18, size // 2)
            w.u32(p + 0x1C, size)
        return [p, flag]
    return setup


def counted(n, flag):
    def setup(w):
        p = w.alloc(0x10)
        w.u64(p, w.va("??_7Buffer@rdv@@6B@"))
        w.u32(p + 8, n)
        return [p, flag]
    return setup


CASES += [
    {"name": "??_GRefCountedObject@rdv@@UEAAPEAXI@Z", "ret": "ptr",
     "fakes": {FREE: lambda r: r.m.free(r.arg(0))}, "observe": {FREE: 1},
     "inputs": [counted(n, flag) for n in (0, 1, 4, 0xFFFFFFFF) for flag in (0, 1)]},
    {"name": "??_GBuffer@rdv@@UEAAPEAXI@Z", "ret": "ptr",
     "fakes": {FREE: lambda r: r.m.free(r.arg(0)), FREE_BUFFER: release_pool, FREE_DATA: release_pool},
     "observe": {FREE: 1, FREE_BUFFER: 2, FREE_DATA: 2},
     "inputs": [buffer(n, flag) for n in (0, 1, 32, 1023, 1024, 1025, 8192) for flag in (0, 1)]},
]
