"""P0171: what follows the running mission when all missions are deleted. P0175: stopping an effect of the screen."""
import struct

from session import Session

CLEANUP, HACKS = "?Cleanup@CMissionManager@@QEAAXXZ", "?ms_instance@HackManager@@1PEAV1@EA"


def cleaned(call):
    with Session(call) as s:
        m, w = s.m, s.w
        deleted = []
        original = m.u64(m.recon.exports["__imp_original$" + CLEANUP])
        m.use({original: lambda r: deleted.append(r.arg(0)) or 0}, None, {})
        before = bytes(0x18) + struct.pack("<QQ", 1, 0x1234) + b"\x05" * 0x50
        hacks = w.alloc(before)
        w.u64(w.va(HACKS), hacks)
        s.run(CLEANUP, [0x4000])
        assert deleted == [0x4000]
        assert m.read(hacks, len(before)) == bytes(0x28) + b"\x05" * 0x50, "the mission is forgotten, nothing else is touched"
        w.u64(w.va(HACKS), 0)  # before there is a HackManager
        s.run(CLEANUP, [0x5000])
        assert deleted == [0x4000, 0x5000]


STOP = "?StopFX@CPostFxManager@@QEAAXV?$TEntityHandle@VCEntity@@@@AEBVCNoCaseStringID@@K@Z"


def stopped(call):
    for manager, references in ((0x5000, 1), (0, 2), (0, 1)):
        with Session(call) as s:
            m, w = s.m, s.w
            calls, deleted = [], []
            m.use({m.u64(m.recon.exports["__imp_original$" + STOP]): lambda r: calls.append([r.arg(i) for i in range(4)]) or 0,
                   "?Delete@CEntityProxy@@AEAAXXZ": lambda r: deleted.append(r.arg(0)) or 0}, None, {})
            proxy = w.alloc(struct.pack("<QiiQ", 0, references, 0, 0))
            handle = w.alloc(struct.pack("<Q", proxy))
            s.run(STOP, [manager, handle, 0x600, 3])
            if manager:
                assert calls == [[manager, handle, 0x600, 3]] and not deleted, "with a manager it is the original's"
            else:
                assert calls == [] and deleted == ([proxy] if references == 1 else []), "the handle is given back"
                assert struct.unpack("<i", m.read(proxy + 8, 4))[0] == references - 1


CASES = [{"name": STOP, "ret": "void", "check": stopped},
         {"name": CLEANUP, "ret": "void", "check": cleaned}]
