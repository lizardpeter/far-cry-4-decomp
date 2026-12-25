"""P0132: the step "the world is loaded" is finished also when the host begins it after the guest's world was there."""
import struct

UPDATE = "?DoUpdate@CNetGameCtrlStateBaseSynchOp@@MEAAXM@Z"
LOAD, UNLOAD, START = 0x1826BF700, 0x1826BF7A0, 0x1826BF5F0  # vtables of the operations ...OnLoadWorldSync and so on
MANAGER, SESSIONS = 0x182D1E598, 0x182CEAB00
MINE, OTHER = 0x1111, 0x2222


def note(name, result=None):
    def fake(r):
        r.m.calls.append((name, *[r.arg(i) & 0xFFFFFFFF for i in range(1, 3)]))
        return result
    return fake


def finish(name):
    """The manager's OnLoadWorld and OnUnloadWorld: finish the first state if it is active."""
    def fake(r):
        r.m.calls.append((name,))
        state = r.m.u64(r.m.u64(r.m.u64(r.arg(0) + 0x68) + 0x10))
        if r.m.read(state + 9, 1) != b"\0":
            r.m.write(state + 8, b"\1")
        return 0
    return fake


def synched(r):
    listed = r.arg(0) + 0x100
    missing = struct.unpack("<I", r.m.read(listed, 4))[0]
    r.m.calls.append(("synched?", r.arg(2) & 0xFF, r.arg(3) & 0xFF))
    if missing:
        r.m.write(r.arg(4), struct.pack("<QII", listed + 4, missing, 0))
    return not missing


FAKES = {"?IsHostingCurrentSession@CSessionManager@@QEBA_NXZ": lambda r: r.m.read(r.arg(0), 1)[0],
         0x180098480: lambda r: r.arg(0) + 0x10,  # CDynamicType::GetObjectTypeId
         "?OnLoadWorld@CNetGameControllerManager@@QEAAXXZ": finish("load"),
         "?OnUnloadWorld@CNetGameControllerManager@@QEAAXXZ": finish("unload"),
         "?IsPeersStateSynched@CNetGameControllerManager@@QEAA_NAEBVCStringID@@_N1AEAV?$ndVector@KVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@Z": synched,
         "?KickPeer@CNetGameControllerManager@@QEAAXKAEBVCStringID@@@Z": lambda r: r.m.calls.append(("kick", r.arg(1) & 0xFFFFFFFF)) or 0,
         "?ClearAndFree@?$ndVector@HVNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@QEAAXXZ": lambda r: 0,
         0x180A83580: lambda r: r.m.calls.append(("done", r.arg(1) & 0xFFFFFFFF)) or 0}  # CGameOperation::SetState


def step(vtable, resolved, active, host=0, or_active=0, missing=(), late=False, other_active=0, machine=True):
    def setup(w):
        def state(kind, r, a):
            return w.alloc(struct.pack("<QBB6xI", 0, r, a, kind) + bytes(12))
        states = w.alloc(struct.pack("<QQ", state(MINE, resolved, active), state(OTHER, 0, other_active)))
        m = w.alloc(struct.pack("<QQQI", 0, 0, states, 2) + bytes(0x100))
        manager = w.alloc(bytes(0x68) + struct.pack("<Q", m if machine else 0) + bytes(0x90) + struct.pack(f"<I{len(missing)}I", len(missing), *missing))
        w.u64(MANAGER, manager)
        w.u64(SESSIONS, w.alloc(bytes([host]) + bytes(15)))
        o = bytearray(0x50)
        struct.pack_into("<Q", o, 0, vtable)
        struct.pack_into("<IIff", o, 0x34, 1, 0, 200.0 if late else 5.0, 160.0)
        struct.pack_into("<IBBB", o, 0x48, MINE, 0, or_active, 1)
        return [w.alloc(o), ("f", 0.1)]
    return setup


def began_after(call):
    for vtable, name in ((LOAD, "load"), (UNLOAD, "unload")):
        waiting = step(vtable, 0, 1)
        call(waiting, original=True)
        assert call.observed == [], "the original leaves the step as it is, in every frame"
        call(waiting)
        assert call.observed == [(name,), ("done", 2)], f"finished as soon as the host has begun it: {call.observed}"
        call(step(vtable, 0, 0))
        assert call.observed == [], "not before the host has begun it"


SAME = [step(v, r, a, host, both, missing, late, other)
        for v in (LOAD, UNLOAD, START) for r, a in ((1, 0), (1, 1), (0, 0)) for host in (0, 1) for both in (0, 1)
        for missing, late in (((), False), ((7,), False), ((7, 9), True)) for other in (0, 1)]
SAME += [step(START, 0, 1, host, both, missing, late) for host in (0, 1) for both in (0, 1)
         for missing, late in (((), False), ((7,), False), ((7, 9), True))]
SAME.append(step(LOAD, 0, 1, machine=False))
CASES = [{"name": UPDATE, "ret": "void", "check": began_after, "same": SAME, "fakes": FAKES}]
