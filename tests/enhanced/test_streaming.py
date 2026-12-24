"""P0066, P0067, P0068: reads from archives, unpacking, and the streaming thread's queue."""
import struct

import test_core_streaming as faithful

state = {}
FILE, SECOND = 0x7C, 0x9000


def log(name, count, fn=lambda r: 1):
    def model(r):
        r.m.calls.append((name, *(r.arg(i) & 0xFFFFFFFF if i else r.arg(i) for i in range(count))))
        return fn(r)
    return model


def names(call):
    return [c[0] for c in call.observed]


def address_of(w, static):
    """One of the replacements' own variables."""
    found = [va for n, va in w.m.recon.exports.items() if static in n]
    assert len(found) == 1, found
    state["entries"] = found[0]
    return found[0]


# --- archives
def archive(read_only=1, table="??_7CPhysicalFile@@6B@", system="??_7CNativeFileSystem@@6B@", offset=0x123456789, **answers):
    def setup(w):
        state.clear()
        state.update(answers)
        fs = w.alloc(struct.pack("<Q", w.va(system)))
        dat = w.alloc(struct.pack("<QQQQQQ", w.va(table), FILE, 5, 0xFFFFFFFFFF, fs, 0))
        va = w.alloc(bytes(0x108))
        w.u64(va + 0x40, dat)
        w.u8(va + 0x9A, read_only)
        w.u64(va + 0xC0, va + 0xC8)
        return [va, w.alloc(bytes(64)), offset, 16]
    return setup


def read_file(r):
    overlapped = r.arg(4)
    _, _, low, high, event = struct.unpack("<QQIIQ", r.read(overlapped, 32))
    r.m.calls.append(("ReadFile", r.arg(0), low | high << 32, event, r.arg(2) & 0xFFFFFFFF))
    if state.get("fails"):
        state["error"] = 5
        return 0
    r.write(r.arg(1), b"positional data!"[:r.arg(2)])
    state["error"] = state.get("read_error", 997)
    return 0 if state.get("read_error") else state.get("at_once", 1)


def result(r):
    r.m.calls.append(("Result", r.arg(0)))
    if state.get("end"):
        state["error"] = 38
        return 0
    r.write(r.arg(2), struct.pack("<I", 16))
    return 1


FILES = {"ReOpenFile": log("ReOpen", 4, lambda r: state.get("handle", SECOND)), "ReadFile": read_file, "GetOverlappedResult": result,
         "GetLastError": lambda r: state["error"], "CreateEventA": log("CreateEvent", 3, lambda r: 0xE000), "CloseHandle": log("Close", 1),
         "EnterCriticalSection": log("Enter", 0), "LeaveCriticalSection": log("Leave", 0)}


def original_read(r):
    r.m.calls.append(("Original", r.arg(1), r.arg(3) & 0xFFFFFFFF))
    r.write(r.arg(2), b"the original way")
    return 16


READ_AT = {"?ReadAt@CPhysicalFile@@UEAAK_KPEAXK@Z": original_read}


def read(call):
    for at_once in (0, 1):
        assert call(archive(at_once=at_once)) == 16 and b"positional data!" in call.heap
        assert ("ReadFile", SECOND, 0x123456789, 0xE000, 16) in call.observed, call.observed
        assert ("ReOpen", FILE, 0x80000000, 3, 0x40000000) in call.observed
        assert names(call).index("Leave") < names(call).index("ReadFile"), "no lock during the read"
    call(archive(), original=True)
    assert names(call) == ["Enter", "Original", "Leave"], "the original should read under its lock"
    assert call(archive(end=1)) == 0 and "Original" not in names(call), "the end of the file is no error"
    for other in (dict(read_only=0), dict(fails=1), dict(handle=0xFFFFFFFFFFFFFFFF), dict(read_error=5),
                  dict(system="??_7CPhysicalFile@@6B@")):
        assert call(archive(**other)) == 16 and b"the original way" in call.heap, f"{other}: {call.observed}"


def destroy(call):
    call(lambda w: [w.alloc(bytes(0x108))])
    assert "Close" not in names(call), "it was never read"
    for handle, closed in ((SECOND, 1), (0xFFFFFFFFFFFFFFFF, 0)):
        def known(w):
            va = w.alloc(bytes(0x108))
            w.write(address_of(w, "s_entries") + 0x20, struct.pack("<QQ", va, handle))
            return [va]
        call(known)
        assert names(call).count("Close") == closed, call.observed
        entry = call.globals
        assert not any(entry.get(state["entries"] + 0x20 + i) for i in range(8)), "the entry stays behind"


# --- LZO
def unpack(call):
    assert call(faithful.unpack(80, 20)) == 1 and "Enter" not in names(call), "no lock"
    assert not any(c[0] == "NMalloc" for c in call.observed)
    assert [c[1] for c in call.observed if c[0] == "VirtualAlloc"] == [0x40000], call.observed
    call(faithful.unpack(80, 20), original=True)
    assert "Enter" in names(call)
    assert call(faithful.unpack(80, 20, result=-6)) == 0 and call(faithful.unpack(80, 20, written=79)) == 0
    # The same output as the original
    call(faithful.unpack(80, 20))
    ours = call.heap[0x100:0x180]
    call(faithful.unpack(80, 20), original=True)
    assert ours == call.heap[0x100:0x180]


# --- the streaming thread
def queue(call):
    for p in range(3):
        call(faithful.request(p, (1, 2, 3)))
        ours = call.heap
        call(faithful.request(p, (1, 2, 3)), original=True)
        assert ours == call.heap, "the queues"

    def with_event(w):
        w.u64(address_of(w, "s_requested"), 0xE700)
        return faithful.request(0, (0, 0, 0))(w)
    call(with_event)
    assert [n for n in names(call) if n != "NMalloc"] == ["Enter", "Leave", "SetEvent"] and call.observed[-1][1] == 0xE700, call.observed


def waited(r):
    if r.arg(0) == 0xE000:
        r.m.calls.append(("Wait", r.arg(1)))
        return 0
    return faithful.try_wait(r)


def turn(queued, turns=2):
    def setup(w):
        faithful.loop(turns)(w)
        return [faithful.device(w, queued)]
    return setup


def loop(call):
    call(turn((0, 0, 0)))
    assert names(call).count("Wait") == 2 and ("Wait", 2) in call.observed and "UpdateStreamingThread" not in names(call)
    assert names(call).count("UpdateAudioStreams") == 2
    for q in ((1, 0, 0), (0, 1, 0), (0, 0, 1)):
        call(turn(q))
        assert names(call).count("UpdateStreamingThread") == 2 and "Wait" not in names(call), q
    call(turn((0, 0, 0)), original=True)
    assert names(call).count("UpdateStreamingThread") == 2, "the original should leave the waiting to it"


DEVICE = "@StreamingDevice@@"
LOOP = next(c for c in faithful.CASES if c["name"].startswith("?Run"))
CASES = [
    {"name": "?Read@CNomadArchive@@QEAAKPEAX_KK@Z", "ret": "u32", "check": read, "imports": FILES, "fakes": READ_AT},
    {"name": "??1CNomadArchive@@QEAA@XZ", "ret": "void", "check": destroy, "imports": {**FILES, "DeleteCriticalSection": log("Delete", 0)}},
    {"name": "?LZO_DecompressInPlace@@YA_NPEAXK0K@Z", "ret": "bool", "check": unpack,
     "fakes": {"lzo1x_decompress": faithful.lzo, **faithful.BUFFER},
     "imports": {**faithful.IMPORTS, "VirtualFree": log("VirtualFree", 1),
                 "VirtualAlloc": lambda r: (r.m.calls.append(("VirtualAlloc", r.arg(1))), r.alloc(r.arg(1)))[1]}},
    {"name": "?QueueRequest" + DEVICE + "QEAAXPEAVStreamingRequest@@@Z", "ret": "void", "check": queue,
     "imports": {**faithful.IMPORTS, "SetEvent": log("SetEvent", 1)}, "same": [faithful.request(1, (0, 0, 0))]},
    {**LOOP, "check": loop, "imports": {**faithful.IMPORTS, "CreateEventA": lambda r: 0xE000, "WaitForSingleObject": waited}},
]
