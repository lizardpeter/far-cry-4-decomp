"""P0122: texts that are too long for printf's buffer"""
import struct

import test_core_containers_stringutils as strings
from session import Session

ROOM = 0x1000
NARROW, WIDE = f"?printf@ndStringUtils@@YA?B{strings.S}PEBDZZ", f"?printf@ndStringUtils@@YA?B{strings.W}PEBGZZ"


def cut(name, width):
    def check(call):
        with Session(call) as s:
            for n in (10, ROOM - 2, ROOM - 1, ROOM, ROOM + 1, 3 * ROOM):
                s.m.reset()
                text = "".join(chr(65 + i % 26) for i in range(n))
                encode = (lambda t: t.encode("utf-16-le") + b"\0\0") if width == 2 else lambda t: t.encode() + b"\0"
                out = s.w.alloc(bytes(8))
                s.run(name, [out, s.w.alloc(encode("%s")), s.w.alloc(encode(text) if width == 1 else text.encode() + b"\0")])
                block = s.m.u64(out)
                length = struct.unpack("<Q", s.m.read(block + 8, 8))[0]
                want = text[:ROOM - 1]
                assert length == len(want), f"{length} characters for {n}"
                assert s.m.read(block + 24, width * (length + 1)) == encode(want)
    return check


def case(name, width):
    c = next(c for c in strings.CASES if c["name"] == name)
    return {**c, "same": c["inputs"], "check": cut(name, width)}


CASES = [case(NARROW, 1), case(WIDE, 2)]
