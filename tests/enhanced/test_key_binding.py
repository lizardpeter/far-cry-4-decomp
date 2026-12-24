"""P0118: the keys that the key binding screen didn't know"""
import struct

import test_raw_input as raw
from harness import World
from session import Session
from test_raw_input import BREAK, E0, key

SCREEN = "?UpdateNotification@CFCXOptionUI@@UEAAXXZ"
APPLY = "?ApplyRemapping@CFCXOptionUI@@AEAAXW4DeviceType@HID@@E@Z"
NAMES = "??0SParseInputXML@CInputController@@QEAA@XZ"
PICTURE = "?GetImageNameForHID@SignalImageDatabase@@QEBA?AV?$ndStringBase@G@@K@Z"
FROM_HID = "?GetInputStringForHidInput@CInputController@@QEBAXW4DeviceType@HID@@EAEAV?$ndStringBase@D@@@Z"
ENTRY = ("?Reference@?$SacMap@V?$ndStringBase@D@@HVndMapContainerInterface@@V?$TagMarker@$0A@@Gear@@U?$IsLessThanFunctor@"
         "V?$ndStringBase@D@@@4@@Gear@@IEAAAEAV?$SacPair@$$CBV?$ndStringBase@D@@H@2@AEBV?$ndStringBase@D@@@Z")
KEYS = ((0x1D, E0, 0xE4, 0xE0), (0x36, 0, 0xE5, 0xE1), (0x38, E0, 0xE6, 0xE2), (0x1C, E0, 0x58, 0x28), (0x56, 0, 0x64, 0x31))

HANDLES = "?GetAllDeviceHandles@InputManager@HID@@QEBAXAEAV?$ndVector@VCInputDeviceHandle@HID@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@@Z"
NO_DEVICES = {"?GetInstance@InputMapper@HID@@SAPEAV12@XZ": lambda r: 0x7000,
              HANDLES: lambda r: 0, "?IsInputDown@Device@Controls@HID@@UEAA_NE@Z": lambda r: 0}
NO_KEY = "?IsInputPressed@Device@Controls@HID@@UEAA_NE@Z"  # what the original asks for each key that it knows


def screen(call):
    m = call.machine
    m.use({APPLY: lambda r: r.m.calls.append(("apply", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2) & 0xFF)),
           **NO_DEVICES, NO_KEY: lambda r: r.m.calls.append(("original",))}, None, raw.IMPORTS)
    m.reset()
    g = raw.Game(World(m)).device("Keyboard")
    assert g.acquire()
    ui = g.w.alloc(bytes(0x200))

    def look():
        m.calls.clear()
        m.call(m.recon.exports[SCREEN], [ui + 0x108], "void")
        return [c for i, c in enumerate(m.calls) if c[0] in ("apply", "original") and c not in m.calls[:i]]

    for code, flags, usage, twin in KEYS:
        for bound in (False, True):  # so that it is no twin any more
            if bound:
                g.value(usage)
            g.frame()
            assert look() == [("original",)], "no key, no binding"
            g.input(key(code, flags))
            g.frame()
            got = look()
            assert got == [("apply", ui, 2, usage)], f"{usage:X}, bound {bound}: {got}"
            g.frame()
            assert look() == [("original",)], "a key that is held is bound once"
            g.input(key(code, flags | BREAK))
            g.frame()
        g.value(usage)
        look()
        g.input(key(code, flags))
        g.frame()
        assert g.value(twin) == 1.0, "a key without a binding of its own any more isn't its twin again"
        g.input(key(code, flags | BREAK))
        g.frame()
    g.input(key(0x1E))
    g.frame()
    assert look() == [("original",)], "the other keys are the original's"
    m.reset()


def names(call):
    """What the profile stores is what is read back"""
    m = call.machine
    with Session(call) as s:
        table = s.w.alloc(bytes(0x400))
        s.run(NAMES, [table])
        for name, usage in (("RCONTROL", 0xE4), ("RSHIFT", 0xE5), ("RALT", 0xE6), ("SLASHNONUS", 0x64), ("NUMPADENTER", 0x58), ("ENTER", 0x28)):
            pair = s.run(ENTRY, [table + 0xC0, s.w.alloc(struct.pack("<Q", s.w.string(name)))], "ptr", original=True)
            got = struct.unpack("<I", s.m.read(pair + 8, 4))[0]
            assert got == usage, f"{name} is {got:X}"
        # the other way, as the screen asks for it: with the replacement in place, as the loader puts it
        at = s.m.vas[NAMES][0]
        s.m.write(at, s.m.read(at, 5))
        s.m.mu.mem_write(at, b"\xE9" + struct.pack("<i", s.m.recon.exports[NAMES] - at - 5))
        s.m.mu.ctl_remove_cache(at, at + 16)
        for usage, name in ((0x58, b"KB.NUMPADENTER"), (0xE4, b"KB.RCONTROL"), (0x64, b"KB.SLASHNONUS")):
            out = s.w.alloc(bytes(8))
            s.run(FROM_HID, [0, 2, usage, out], original=True)
            assert s.m.u64(out) and s.m.cstr(s.m.u64(out) + 24) == name, f"{usage:X} has no name to be stored by"
    m.mu.ctl_remove_cache(at, at + 16)


def picture(call):
    with Session(call) as s:
        def shown(usage, original=False):
            out = s.w.alloc(b"\xCD" * 8)
            s.run(PICTURE, [database, out, 2 << 16 | usage], original=original)
            return s.m.wstr(s.m.u64(out) + 24)

        def text(t):
            return struct.pack("<Q", s.w.alloc(struct.pack("<QQQ", 1, len(t), len(t) + 1) + t.encode("utf-16-le") + b"\0\0"))
        rows = [struct.pack("<Q", 0)] * 0xE8
        rows[0x31], rows[0xE4] = text("key_43"), text("key_29")
        database = s.w.alloc(bytes(8) + s.w.vector(rows) + bytes(0x40))
        assert shown(0x64) == "key_43" and shown(0x64, original=True) == "key_0"
        assert shown(0xE4) == "key_29" and shown(0x31) == "key_43" and shown(0x99) == "key_0"


CASES = [{"name": SCREEN, "ret": "void", "imports": raw.IMPORTS, "check": screen},
         {"name": NAMES, "ret": "ptr", "fakes": NO_DEVICES, "check": names},
         {"name": PICTURE, "ret": "ptr", "check": picture}]
