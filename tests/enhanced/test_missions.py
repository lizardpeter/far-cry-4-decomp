"""P0171: what follows the running mission when all missions are deleted."""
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


CASES = [{"name": CLEANUP, "ret": "void", "check": cleaned}]
