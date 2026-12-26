"""Scalar deleting destructors in the core file, string, factory and task code."""
import struct

from filefixtures import vtable
from test_core_file_archivemanager import CLOSED, SOME, manager
from test_core_file_path import SETS as PATHS, paths
from test_core_mem import END, FREE, NFREE, START
from test_core_shearsexec import DESTROY, task as loner
from test_core_strings_extensionconfig import SETS, config
from test_core_thread import IMPORTS, log, synch, thread

CASES = []
# A CRT delete and an engine NFree must remain distinguishable even when both release the same address.
DELETE = {**IMPORTS, "??3@YAXPEAX@Z": log("operator delete", 1, lambda r: r.m.free(r.arg(0)))}
FACTORY = "?$CFactory@VCDynamicType@@VCCritSection@@"


def deleting(cls, makers, access="U", **more):
    """Zero destroys the object in place, one also frees it."""
    inputs = [(lambda w, m=m, f=f: [m(w), f]) for m in makers for f in (0, 1)]
    CASES.append({"name": f"??_G{cls}@@{access}EAAPEAXI@Z", "ret": "ptr", "inputs": inputs, "imports": DELETE,
                  "note": "Scalar deleting destructor, modes 0 and 1", **more})


def factory(w, count, outer):
    rows = [struct.pack("<IIIIQ", i + 1, 0, 0, 0, 0x100 + i) for i in range(count)]
    offset = 8 if outer else 0
    obj = w.alloc(bytes(offset + 0x48))
    if outer:
        w.u64(obj, vtable(w, "CDynamicTypeFactory"))
    w.u64(obj + offset, vtable(w, FACTORY))
    w.write(obj + offset + 8, w.vector(rows))
    w.u64(obj + offset + 0x18, obj + offset + 0x20)
    return obj


def path(w, fields, location):
    """NFree is inlined here. Exercise its two range checks and both kinds of page."""
    p = paths(w, **fields)
    w.u64(w.va(START), p + 1 if location == "below" else p)
    w.u64(w.va(END), p if location == "end" else p + 0x10000)
    w.u8(w.va("ms_PageMapping"), 0xFF if location == "unused" else 8)
    return p


def scheduler_thread(w, handle, started):
    t = thread(w, "??_7CSchedulerThread@CScheduler@@6B@", h=handle, started=started, size=0x128)
    w.write(t + 0x118, struct.pack("<QQ", w.alloc(0x120), 0xF100))
    return t


def private_task(w, ownership, completion):
    t = loner(w, ownership == "owned")
    w.u64(t, vtable(w, "NomadPrivateLonerTask@Private"))
    if ownership == "null":
        w.u64(t + 0x40, 1 << 63)  # ownership bit set, invoker pointer null
    if completion:
        w.u64(t + 0x30, w.alloc(24))
        # The base task releases its completion function through Gear's external allocator.
        settings = w.va("?g_CurrentConfig@RunTimeConfig@Gear@@0Urun_time_config@2@A")
        w.u64(settings + 0x178, w.alloc(struct.pack("<QQQ", 0, 0, w.va(NFREE))))
    return t


def inflater(w, safe):
    return w.alloc(struct.pack("<Q", vtable(w, "LzoInflate@Gear")) + b"\xCC" * 32 + bytes([safe]) + b"\xAA" * 7)


deleting("LzoInflate@Gear", [lambda w, s=s: inflater(w, s) for s in (0, 1)], observe={"??1Lzo@Gear@@UEAA@XZ": 1})
deleting("CNomadArchiveManager", [lambda w: manager(w, levels=()), lambda w: manager(w, SOME)], fakes=CLOSED)
deleting("CExtensionConfig", [lambda w, c=c: config(w, c) for c in SETS], access="M")
deleting("CDynamicTypeFactory", [lambda w, n=n: factory(w, n, True) for n in (0, 1, 5)], access="M")
deleting(FACTORY, [lambda w, n=n: factory(w, n, False) for n in (0, 1, 5)])
deleting("CNomadPath", [lambda w, s=s, p=p: path(w, s, p) for s in PATHS for p in ("below", "end", "unused", "bucket")],
         access="M", real=[NFREE], fakes={FREE: log("BucketFree", 1, lambda r: r.m.free(r.arg(0))),
                                        "?Free@MemMngLowLevelAlloc@@YAXPEAX@Z": log("LowFree", 1, lambda r: r.m.free(r.arg(0)))})
deleting("CTaskSynch", [lambda w: synch(w, False)])
deleting("CTaskSynchLock", [lambda w: synch(w, True)])
deleting("CSchedulerThread@CScheduler", [lambda w, h=h, s=s: scheduler_thread(w, h, s)
                                        for h in (0, 0x500, 0x501) for s in (0, 1)])
deleting("NomadPrivateLonerTask@Private", [lambda w, o=o, c=c: private_task(w, o, c)
                                          for o in ("borrowed", "owned", "null") for c in (0, 1)],
         fakes={DESTROY: log("destroy", 2)}, observe={"??1LonerTask@Shears@Gear@@UEAA@XZ": 1})
